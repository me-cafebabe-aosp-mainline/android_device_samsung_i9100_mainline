/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "FimcScaler.h"

#include <cutils/properties.h>
#include <drm/drm_fourcc.h>
#include <fcntl.h>
#include <fimc_m2m.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstring>

#include "drm/DrmDevice.h"
#include "utils/log.h"

namespace android::drm_hwcomposer {

namespace {

constexpr int kFenceTimeoutMs = 1000;
// A setup that keeps failing would otherwise reopen the node on every frame.
constexpr int kMaxFailures = 5;
// Every failure costs a close and reopen, so the latch is retried only this
// rarely; a camera holding the node would otherwise be fought over each frame.
constexpr std::chrono::seconds kRetryCooldown{5};
// FIMC destination width granularity (fimc-core.c min_out_pixsize default) and
// height granularity (min_vsize_align).
constexpr uint32_t kDstWidthAlign = 16;
constexpr uint32_t kDstHeightAlign = 2;
constexpr uint32_t kMinDstWidth = 16;
constexpr uint32_t kMinDstHeight = 8;
constexpr uint32_t kBytesPerPixel565 = 2;
constexpr uint32_t kBytesPerPixel32 = 4;
// A layer that changes faster than this is animating; a FIMC open, configure
// and job per frame would cost more than the GPU pass it replaces.
constexpr std::chrono::milliseconds kMinRgb32Interval{100};

// The acquire fence of the client buffer must be signalled before FIMC reads
// it.
bool WaitFence(const SharedFd &fence) {
  if (!fence) {
    return true;
  }
  pollfd pfd = {.fd = *fence, .events = POLLIN, .revents = 0};
  int ret = 0;
  do {
    ret = poll(&pfd, 1, kFenceTimeoutMs);
  } while (ret == -1 && errno == EINTR);
  return ret > 0 && (pfd.revents & POLLERR) == 0;
}

struct Route {
  uint32_t src_fourcc;
  uint32_t dst_fourcc;
  uint32_t dst_drm_format;
  uint32_t dst_bytes_per_pixel;
};

// Returns how FIMC can turn |bi| into a scanout buffer as laid out, if it can.
std::optional<Route> SelectRoute(const BufferInfo &bi) {
  if (bi.prime_fds[0] <= 0 || (bi.modifiers[0] != DRM_FORMAT_MOD_LINEAR &&
                               bi.modifiers[0] != DRM_FORMAT_MOD_INVALID)) {
    return std::nullopt;
  }
  if (bi.format == DRM_FORMAT_RGB565) {
    if (bi.pitches[0] != bi.width * kBytesPerPixel565) {
      return std::nullopt;
    }
    return Route{V4L2_PIX_FMT_RGB565, V4L2_PIX_FMT_RGB565, DRM_FORMAT_RGB565,
                 kBytesPerPixel565};
  }
  // FIMC has only V4L2_PIX_FMT_BGR32 (B, G, R, X in memory) and reads and
  // writes it with the same channel order, so R/B-swapped gralloc formats go
  // through unchanged when the output is labelled with the same order. FIMC
  // drops the source alpha, hence the X formats on the output; an alpha layer
  // is only safe when it is opaque, which is the case for the wallpaper.
  if (bi.format == DRM_FORMAT_ABGR8888 || bi.format == DRM_FORMAT_XBGR8888 ||
      bi.format == DRM_FORMAT_ARGB8888 || bi.format == DRM_FORMAT_XRGB8888) {
    // FIMC strides by the format width, and wants 16 pixel and 2 line
    // multiples; a padded gralloc pitch (1080 wide, pitch 4352) is set as the
    // width and the crop stays inside the real one.
    if (bi.pitches[0] % kBytesPerPixel32 != 0 ||
        bi.pitches[0] / kBytesPerPixel32 < bi.width ||
        (bi.pitches[0] / kBytesPerPixel32) % kDstWidthAlign != 0 ||
        bi.height % kDstHeightAlign != 0) {
      return std::nullopt;
    }
    const bool bgr = bi.format == DRM_FORMAT_ABGR8888 ||
                     bi.format == DRM_FORMAT_XBGR8888;
    return Route{V4L2_PIX_FMT_BGR32, V4L2_PIX_FMT_BGR32,
                 bgr ? DRM_FORMAT_XBGR8888 : DRM_FORMAT_XRGB8888,
                 kBytesPerPixel32};
  }
  // FIMC YUV420 is Y, Cb, Cr in one buffer with the chroma pitch at half the
  // luma pitch; any other gralloc layout is left to the GPU.
  if (bi.format == DRM_FORMAT_YUV420 && bi.prime_fds[1] == bi.prime_fds[0] &&
      bi.prime_fds[2] == bi.prime_fds[0] && bi.pitches[0] == bi.width &&
      bi.pitches[1] == bi.width / 2 && bi.pitches[2] == bi.width / 2 &&
      bi.offsets[0] == 0 && bi.offsets[1] == bi.width * bi.height &&
      bi.offsets[2] == bi.offsets[1] + (bi.width / 2) * (bi.height / 2)) {
    return Route{V4L2_PIX_FMT_YUV420, V4L2_PIX_FMT_RGB565, DRM_FORMAT_RGB565,
                 kBytesPerPixel565};
  }
  return std::nullopt;
}

}  // namespace

auto LayerConverter::Create(DrmDevice &drm) -> std::shared_ptr<LayerConverter> {
  return std::make_shared<FimcScaler>(drm);
}

bool FimcScaler::Geometry::operator==(const Geometry &o) const {
  return std::memcmp(this, &o, sizeof(Geometry)) == 0;
}

auto FimcScaler::Convert(const LayerData &src,
                         std::pair<uint32_t, uint32_t> display_size,
                         bool input_changed, std::optional<LayerData> &out)
    -> Status {
  if (!property_get_bool("vendor.hwc.drm.fimc_scale", false)) {
    return Status::kNotApplicable;
  }
  if (failures_ >= kMaxFailures &&
      std::chrono::steady_clock::now() - latched_at_ >= kRetryCooldown) {
    failures_ = 0;
  }
  // Rotation and flips need FIMC controls and a rotated output size; those
  // layers stay with the GPU.
  if (failures_ >= kMaxFailures || !src.bi ||
      !src.pi.RequireScalingOrPhasing() || src.pi.transform.rotate90 ||
      src.pi.transform.hflip || src.pi.transform.vflip) {
    return Status::kNotApplicable;
  }
  const auto route = SelectRoute(*src.bi);
  const auto &frame = *src.pi.display_frame.i_rect;
  const auto &crop = *src.pi.source_crop.f_rect;
  if (!route || frame.left < 0 || frame.top < 0 ||
      frame.right > static_cast<int32_t>(display_size.first) ||
      frame.bottom > static_cast<int32_t>(display_size.second) ||
      frame.Width() < static_cast<int32_t>(kMinDstWidth) ||
      frame.Height() < static_cast<int32_t>(kMinDstHeight)) {
    return Status::kNotApplicable;
  }

  const auto dst_width = static_cast<uint32_t>(frame.Width());
  const auto dst_height = static_cast<uint32_t>(frame.Height());
  // The plane shows the top-left display-frame part of this larger buffer, so
  // the picture is stretched by under 16 pixels, never cropped by the scaler.
  const uint32_t buf_width = (dst_width + kDstWidthAlign - 1) / kDstWidthAlign *
                             kDstWidthAlign;
  const uint32_t buf_height = (dst_height + kDstHeightAlign - 1) /
                              kDstHeightAlign * kDstHeightAlign;

  const bool one_shot = route->dst_bytes_per_pixel == kBytesPerPixel32;
  if (one_shot) {
    const auto now = std::chrono::steady_clock::now();
    const bool busy = now - last_rgb32_ < kMinRgb32Interval;
    // Retries come at the rate of the other layers; counting them would defer a
    // static wallpaper for as long as something moves above it.
    if (input_changed) {
      last_rgb32_ = now;
    }
    if (busy) {
      return Status::kDeferred;
    }
  }

  // The driver rounds the crop width to 16; picking the nearest multiple here
  // keeps the error under 8 pixels instead of up to 15 on the dropped side.
  auto crop_width = static_cast<uint32_t>(std::lround(crop.Width()));
  const auto crop_left = static_cast<int32_t>(std::floor(crop.left));
  const uint32_t snapped = (crop_width + kDstWidthAlign / 2) / kDstWidthAlign *
                           kDstWidthAlign;
  if (snapped > 0 && crop_left + snapped <= src.bi->width) {
    crop_width = snapped;
  }

  const Geometry geometry = {
      .src_fourcc = route->src_fourcc,
      .dst_fourcc = route->dst_fourcc,
      .dst_drm_format = route->dst_drm_format,
      .dst_bytes_per_pixel = route->dst_bytes_per_pixel,
      .src_width = one_shot ? src.bi->pitches[0] / kBytesPerPixel32
                            : src.bi->width,
      .src_height = src.bi->height,
      .src_pitch = src.bi->pitches[0],
      .crop_left = crop_left,
      .crop_top = static_cast<int32_t>(std::floor(crop.top)),
      .crop_width = crop_width,
      .crop_height = static_cast<uint32_t>(std::lround(crop.Height())),
      .dst_width = buf_width,
      .dst_height = buf_height,
  };

  if (!fd_ || !configured_ || !(*configured_ == geometry)) {
    if (!Configure(geometry)) {
      Close();
      RecordFailure();
      return Status::kFailed;
    }
  }

  OutBuffer &dst = pool_.at(next_);
  if (!WaitFence(src.acquire_fence) ||
      !RunJob(src.bi->prime_fds[0], *dst.prime_fd)) {
    // A job that timed out may still own the queued buffers; start clean.
    Close();
    RecordFailure();
    return Status::kFailed;
  }
  failures_ = 0;
  next_ = (next_ + 1) % kPoolSize;
  if (one_shot) {
    // A static layer is converted once per buffer; holding the node open would
    // block the front camera for as long as the layer exists.
    Close();
  }

  LayerData result = src;
  result.bi = dst.bi;
  result.fb = dst.fb;
  result.acquire_fence = {};
  result.pi.transform = {};
  result.pi.damage = {};
  result.pi.source_crop.f_rect = FRect{0.0F, 0.0F,
                                       static_cast<float>(dst_width),
                                       static_cast<float>(dst_height)};
  out = std::move(result);
  return Status::kConverted;
}

void FimcScaler::RecordFailure() {
  if (++failures_ >= kMaxFailures) {
    latched_at_ = std::chrono::steady_clock::now();
  }
}

auto FimcScaler::Configure(const Geometry &g) -> bool {
  Close();
  // Same node as the decoder's FimcDetiler (highest index): an m2m node accepts
  // several contexts, and it keeps FIMC.0 free for the rear camera.
  int index = fimc_m2m::kMaxVideoNodes;
  fd_ = MakeSharedFd(fimc_m2m::OpenNextNode(index));
  if (!fd_) {
    ALOGW("No FIMC m2m node available");
    return false;
  }

  v4l2_selection crop{};
  crop.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
  crop.target = V4L2_SEL_TGT_CROP;
  crop.r = {g.crop_left, g.crop_top, g.crop_width, g.crop_height};

  if (!fimc_m2m::SetFormat(*fd_, V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE,
                           g.src_fourcc, g.src_width, g.src_height, 1,
                           g.src_pitch) ||
      !fimc_m2m::SetFormat(*fd_, V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE,
                           g.dst_fourcc, g.dst_width, g.dst_height, 1,
                           g.dst_width * g.dst_bytes_per_pixel)) {
    return false;
  }
  // The driver rounds the crop (width to 16) and writes the result back.
  if (fimc_m2m::Ioctl(*fd_, VIDIOC_S_SELECTION, &crop) != 0) {
    ALOGE("FIMC S_SELECTION failed: %s", strerror(errno));
    return false;
  }
  uint32_t src_count = 1;
  uint32_t dst_count = 1;
  if (!AllocatePool(g.dst_width, g.dst_height, g.dst_drm_format,
                    g.dst_bytes_per_pixel) ||
      !fimc_m2m::StartQueue(*fd_, V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE,
                            src_count) ||
      !fimc_m2m::StartQueue(*fd_, V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE,
                            dst_count)) {
    return false;
  }
  configured_ = g;
  ALOGI(
      "FIMC scaler active: %ux%u crop %ux%u+%d+%d (asked %ux%u) -> %ux%u "
      "fourcc 0x%x",
      g.src_width, g.src_height, crop.r.width, crop.r.height, crop.r.left,
      crop.r.top, g.crop_width, g.crop_height, g.dst_width, g.dst_height,
      g.dst_drm_format);
  return true;
}

auto FimcScaler::AllocatePool(uint32_t width, uint32_t height, uint32_t format,
                              uint32_t bytes_per_pixel) -> bool {
  if (pool_[0].fb && pool_[0].bi.width == width &&
      pool_[0].bi.height == height && pool_[0].bi.format == format) {
    return true;
  }
  pool_ = {};
  next_ = 0;
  for (auto &buf : pool_) {
    // Dumb buffers are what the exynos-drm gralloc path ends up with, so FIMC
    // and FIMD can both map them through their IOMMUs.
    drm_mode_create_dumb create{};
    create.width = width;
    create.height = height;
    create.bpp = bytes_per_pixel * 8;
    if (drmIoctl(*drm_->GetFd(), DRM_IOCTL_MODE_CREATE_DUMB, &create) != 0) {
      ALOGE("CREATE_DUMB %ux%u failed: %s", width, height, strerror(errno));
      pool_ = {};
      return false;
    }
    int prime = -1;
    if (drmPrimeHandleToFD(*drm_->GetFd(), create.handle,
                           DRM_CLOEXEC | DRM_RDWR, &prime) != 0) {
      ALOGE("PrimeHandleToFD failed: %s", strerror(errno));
      drm_mode_destroy_dumb destroy{.handle = create.handle};
      drmIoctl(*drm_->GetFd(), DRM_IOCTL_MODE_DESTROY_DUMB, &destroy);
      pool_ = {};
      return false;
    }
    buf.prime_fd = MakeSharedFd(prime);
    buf.bi.width = width;
    buf.bi.height = height;
    buf.bi.format = format;
    buf.bi.pitches[0] = create.pitch;
    buf.bi.prime_fds[0] = prime;
    buf.bi.blend_mode = BufferBlendMode::kNone;
    // On failure the handle is closed by the DrmFbIdHandle destructor.
    buf.fb = DrmFbIdHandle::CreateInstance(&buf.bi, create.handle, *drm_);
    if (!buf.fb || create.pitch != width * bytes_per_pixel) {
      pool_ = {};
      return false;
    }
  }
  return true;
}

auto FimcScaler::RunJob(int src_fd, int dst_fd) -> bool {
  v4l2_plane src_plane{};
  v4l2_plane dst_plane{};
  // A zero plane length makes vb2 use the size of the dma-buf.
  src_plane.m.fd = src_fd;
  dst_plane.m.fd = dst_fd;

  v4l2_buffer src{};
  src.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
  src.memory = V4L2_MEMORY_DMABUF;
  src.length = 1;
  src.m.planes = &src_plane;

  v4l2_buffer dst{};
  dst.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
  dst.memory = V4L2_MEMORY_DMABUF;
  dst.length = 1;
  dst.m.planes = &dst_plane;

  return fimc_m2m::RunJob(*fd_, src, dst);
}

// Closing the node also frees the camera on that FIMC.
void FimcScaler::Close() {
  fd_.reset();
  configured_.reset();
}

}  // namespace android::drm_hwcomposer
