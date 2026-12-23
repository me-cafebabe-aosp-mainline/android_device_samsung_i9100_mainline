/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "fimc_m2m"

#include "fimc_m2m.h"

#include <fcntl.h>
#include <log/log.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <string>

namespace fimc_m2m {
namespace {

// A 1080p job takes a few ms; the bound only keeps a hung job from stalling the caller.
constexpr int kJobTimeoutMs = 200;

// Opening a capture node of FIMC powers up a camera sensor, so the m2m node is picked by its
// sysfs name before anything is opened.
bool IsM2mName(int index) {
    const std::string path = "/sys/class/video4linux/video" + std::to_string(index) + "/name";
    char name[64] = {};
    const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    const ssize_t len = read(fd, name, sizeof(name) - 1);
    close(fd);
    return len > 0 && strncmp(name, "fimc.", 5) == 0 && strstr(name, ".m2m") != nullptr;
}

bool IsM2mNode(int fd) {
    v4l2_capability cap{};
    if (Ioctl(fd, VIDIOC_QUERYCAP, &cap) != 0) return false;
    const uint32_t caps =
            (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps : cap.capabilities;
    return strncmp(reinterpret_cast<const char*>(cap.driver), "exynos4-fimc", sizeof(cap.driver)) ==
                   0 &&
           (caps & V4L2_CAP_VIDEO_M2M_MPLANE);
}

}  // namespace

int Ioctl(int fd, unsigned long request, void* arg) {
    int ret;
    do {
        ret = ioctl(fd, request, arg);
    } while (ret == -1 && errno == EINTR);
    return ret;
}

int OpenNextNode(int& index) {
    while (--index >= 0) {
        if (!IsM2mName(index)) continue;
        const std::string path = "/dev/video" + std::to_string(index);
        const int fd = open(path.c_str(), O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        if (IsM2mNode(fd)) return fd;
        close(fd);
    }
    return -1;
}

bool SetFormat(int fd, v4l2_buf_type type, uint32_t fourcc, uint32_t width, uint32_t height,
               uint32_t num_planes, uint32_t pitch) {
    v4l2_format format{};
    format.type = type;
    auto& pix = format.fmt.pix_mp;
    pix.width = width;
    pix.height = height;
    pix.pixelformat = fourcc;
    pix.field = V4L2_FIELD_NONE;
    pix.num_planes = num_planes;
    if (Ioctl(fd, VIDIOC_S_FMT, &format) != 0) {
        ALOGE("S_FMT type %d failed: %s", type, strerror(errno));
        return false;
    }
    const uint32_t got_pitch = pix.plane_fmt[0].bytesperline;
    if (pix.pixelformat != fourcc || pix.width != width || pix.height != height ||
        pix.num_planes != num_planes || (pitch != 0 && got_pitch != pitch)) {
        ALOGW("Driver adjusted type %d to %ux%u planes %u pitch %u (wanted %ux%u planes %u "
              "pitch %u)",
              type, pix.width, pix.height, pix.num_planes, got_pitch, width, height, num_planes,
              pitch);
        return false;
    }
    return true;
}

bool StartQueue(int fd, v4l2_buf_type type, uint32_t& count) {
    v4l2_requestbuffers reqbufs{};
    reqbufs.count = count;
    reqbufs.type = type;
    reqbufs.memory = V4L2_MEMORY_DMABUF;
    if (Ioctl(fd, VIDIOC_REQBUFS, &reqbufs) != 0 || reqbufs.count < 1) {
        ALOGE("REQBUFS type %d failed: %s", type, strerror(errno));
        return false;
    }
    count = reqbufs.count;
    int arg = type;
    if (Ioctl(fd, VIDIOC_STREAMON, &arg) != 0) {
        ALOGE("STREAMON type %d failed: %s", type, strerror(errno));
        return false;
    }
    return true;
}

bool RunJob(int fd, v4l2_buffer& src, v4l2_buffer& dst) {
    // The job starts once both queues hold a buffer.
    if (Ioctl(fd, VIDIOC_QBUF, &src) != 0 || Ioctl(fd, VIDIOC_QBUF, &dst) != 0) {
        ALOGE("QBUF failed: %s", strerror(errno));
        return false;
    }
    pollfd pfd = {.fd = fd, .events = POLLIN, .revents = 0};
    int ret;
    do {
        ret = poll(&pfd, 1, kJobTimeoutMs);
    } while (ret == -1 && errno == EINTR);
    if (ret <= 0 || (pfd.revents & POLLERR)) {
        ALOGE("Job did not finish: poll=%d revents=0x%x", ret, pfd.revents);
        return false;
    }
    if (Ioctl(fd, VIDIOC_DQBUF, &dst) != 0 || Ioctl(fd, VIDIOC_DQBUF, &src) != 0) {
        ALOGE("DQBUF failed: %s", strerror(errno));
        return false;
    }
    if ((dst.flags | src.flags) & V4L2_BUF_FLAG_ERROR) {
        ALOGE("Job finished with an error");
        return false;
    }
    return true;
}

}  // namespace fimc_m2m
