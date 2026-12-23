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
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "compositor/LayerData.h"
#include "drm/DrmFbImporter.h"
#include "hwc/LayerConverter.h"
#include "utils/fd.h"

namespace android::drm_hwcomposer {

class DrmDevice;

// Samsung FIMD planes cannot scale and have no YUV, so a video or
// wallpaper layer is client composited by the GPU. This runs one Exynos FIMC
// mem-to-mem job per new buffer that scales (and converts) the layer into a
// scanout buffer of the on-screen size (RGB565 for video, XBGR/XRGB8888 for
// 32-bit RGB layers), so the layer can sit on a plane unscaled.
class FimcScaler : public LayerConverter {
 public:
  explicit FimcScaler(DrmDevice &drm) : drm_(&drm) {
  }

  auto Convert(const LayerData &src, std::pair<uint32_t, uint32_t> display_size,
               bool input_changed, std::optional<LayerData> &out)
      -> Status override;

  // Releases the FIMC node; the next Convert() reopens it.
  void Close() override;

 private:
  struct Geometry {
    uint32_t src_fourcc;
    uint32_t dst_fourcc;
    uint32_t dst_drm_format;
    uint32_t dst_bytes_per_pixel;
    uint32_t src_width;
    uint32_t src_height;
    uint32_t src_pitch;
    int32_t crop_left;
    int32_t crop_top;
    uint32_t crop_width;
    uint32_t crop_height;
    uint32_t dst_width;
    uint32_t dst_height;

    bool operator==(const Geometry &o) const;
  };

  struct OutBuffer {
    BufferInfo bi;
    std::shared_ptr<DrmFbIdHandle> fb;
    SharedFd prime_fd;
  };

  static constexpr size_t kPoolSize = 3;

  void RecordFailure();
  auto Configure(const Geometry &geometry) -> bool;
  auto AllocatePool(uint32_t width, uint32_t height, uint32_t format,
                    uint32_t bytes_per_pixel) -> bool;
  auto RunJob(int src_fd, int dst_fd) -> bool;

  DrmDevice *const drm_;
  SharedFd fd_;
  std::optional<Geometry> configured_;
  std::array<OutBuffer, kPoolSize> pool_{};
  size_t next_ = 0;
  int failures_ = 0;
  std::chrono::steady_clock::time_point latched_at_;
  std::chrono::steady_clock::time_point last_rgb32_;
};

}  // namespace android::drm_hwcomposer
