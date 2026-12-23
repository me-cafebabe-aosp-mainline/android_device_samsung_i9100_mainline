// SPDX-License-Identifier: BSD-3-Clause

#define LOG_TAG "FimcDetiler"

#include <android-base/unique_fd.h>
#include <fimc_m2m.h>
#include <linux/videodev2.h>
#include <log/log.h>
#include <string.h>
#include <sys/stat.h>
#include <v4l2_codec2/v4l2/TiledConverter.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

namespace android {
namespace {

// A DMABUF REQBUFS allocates no memory, but each slot pins its last dma-buf until replaced.
constexpr uint32_t kDstSlots = 16;

// An open m2m node makes the camera on the same FIMC fail with EBUSY, and a paused player keeps its
// decoder. Longer than a frame interval, shorter than switching from the player to a camera app.
constexpr auto kIdleRelease = std::chrono::milliseconds(500);

class FimcDetiler : public TiledConverter {
public:
    FimcDetiler(uint32_t width, uint32_t height, uint32_t numSources)
          : mWidth(width), mHeight(height), mNumSources(numSources) {}
    ~FimcDetiler() override;

    bool start();
    bool convert(uint32_t srcIndex, int lumaFd, int chromaFd, int dstFd) override;

private:
    bool openLocked();
    bool setupLocked();
    void releaseWhenIdle();
    uint32_t dstIndexFor(int dstFd);

    const uint32_t mWidth;
    const uint32_t mHeight;
    const uint32_t mNumSources;

    // Guards everything below. Held for a whole job, so the node is never closed under one.
    std::mutex mLock;
    std::condition_variable mWake;
    std::thread mIdleThread;
    bool mStop = false;
    std::chrono::steady_clock::time_point mLastUse;

    ::android::base::unique_fd mFd;
    uint32_t mNumSrc = 1;
    // Inode of the dma-buf resident at each destination index (0 = none), evicted round-robin.
    std::vector<uint64_t> mDstSlots;
    uint32_t mDstNext = 0;
};

FimcDetiler::~FimcDetiler() {
    {
        std::lock_guard<std::mutex> lock(mLock);
        mStop = true;
    }
    mWake.notify_one();
    if (mIdleThread.joinable()) mIdleThread.join();
}

bool FimcDetiler::start() {
    std::lock_guard<std::mutex> lock(mLock);
    if (!openLocked()) return false;
    mIdleThread = std::thread(&FimcDetiler::releaseWhenIdle, this);
    return true;
}

// Only FIMC.0 and FIMC.1 expose an m2m node (FIMC.2/3 are lcd-wb, not probed), and both belong to a
// camera (FIMC.1 front, FIMC.0 rear). This fails when the cameras hold them, and the decoder then
// falls back to the CPU.
bool FimcDetiler::openLocked() {
    int index = fimc_m2m::kMaxVideoNodes;
    for (;;) {
        mFd.reset(fimc_m2m::OpenNextNode(index));
        if (mFd.get() < 0) return false;

        if (setupLocked()) {
            ALOGI("FIMC detile active on /dev/video%d (%ux%u, I420)", index, mWidth, mHeight);
            mLastUse = std::chrono::steady_clock::now();
            mWake.notify_one();
            return true;
        }
        ALOGW("FIMC node /dev/video%d is not usable", index);
    }
}

bool FimcDetiler::setupLocked() {
    uint32_t numDst = kDstSlots;
    mNumSrc = mNumSources;
    if (!(fimc_m2m::SetFormat(mFd.get(), V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, V4L2_PIX_FMT_NV12MT,
                              mWidth, mHeight, 2) &&
          fimc_m2m::SetFormat(mFd.get(), V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, V4L2_PIX_FMT_YUV420,
                              mWidth, mHeight, 1) &&
          fimc_m2m::StartQueue(mFd.get(), V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, mNumSrc) &&
          fimc_m2m::StartQueue(mFd.get(), V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, numDst))) {
        return false;
    }
    mDstSlots.assign(numDst, 0);
    mDstNext = 0;
    return true;
}

void FimcDetiler::releaseWhenIdle() {
    std::unique_lock<std::mutex> lock(mLock);
    while (!mStop) {
        if (mFd.get() < 0) {
            mWake.wait(lock);
            continue;
        }
        const auto deadline = mLastUse + kIdleRelease;
        if (std::chrono::steady_clock::now() < deadline) {
            mWake.wait_until(lock, deadline);
            continue;
        }
        ALOGI("FIMC detile idle, node released");
        mFd.reset();
    }
}

// vb2 keeps the attachment and mapping of a buffer index only while the same dma-buf is queued to
// it again, so a given dma-buf is always queued to the same index.
uint32_t FimcDetiler::dstIndexFor(int dstFd) {
    struct stat st;
    if (fstat(dstFd, &st) != 0) return 0;
    const uint64_t key = st.st_ino;
    for (uint32_t i = 0; i < mDstSlots.size(); ++i) {
        if (mDstSlots[i] == key) return i;
    }
    const uint32_t victim = mDstNext;
    mDstNext = (mDstNext + 1) % mDstSlots.size();
    mDstSlots[victim] = key;
    return victim;
}

bool FimcDetiler::convert(uint32_t srcIndex, int lumaFd, int chromaFd, int dstFd) {
    std::lock_guard<std::mutex> lock(mLock);
    if (mFd.get() < 0 && !openLocked()) return false;

    struct v4l2_plane srcPlanes[VIDEO_MAX_PLANES];
    struct v4l2_plane dstPlanes[VIDEO_MAX_PLANES];
    memset(srcPlanes, 0, sizeof(srcPlanes));
    memset(dstPlanes, 0, sizeof(dstPlanes));

    // A zero plane length makes vb2 use the size of the dma-buf.
    srcPlanes[0].m.fd = lumaFd;
    srcPlanes[1].m.fd = chromaFd;
    dstPlanes[0].m.fd = dstFd;

    struct v4l2_buffer src;
    memset(&src, 0, sizeof(src));
    src.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    src.memory = V4L2_MEMORY_DMABUF;
    src.index = srcIndex % mNumSrc;
    src.length = 2;
    src.m.planes = srcPlanes;

    struct v4l2_buffer dst;
    memset(&dst, 0, sizeof(dst));
    dst.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    dst.memory = V4L2_MEMORY_DMABUF;
    dst.index = dstIndexFor(dstFd);
    dst.length = 1;
    dst.m.planes = dstPlanes;

    const bool done = fimc_m2m::RunJob(mFd.get(), src, dst);
    mLastUse = std::chrono::steady_clock::now();
    return done;
}

}  // namespace

// static
std::unique_ptr<TiledConverter> TiledConverter::create(uint32_t width, uint32_t height,
                                                       uint32_t numSources) {
    auto detiler = std::make_unique<FimcDetiler>(width, height, numSources);
    if (!detiler->start()) return nullptr;
    return detiler;
}

}  // namespace android
