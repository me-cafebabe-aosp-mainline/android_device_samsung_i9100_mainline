/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <linux/videodev2.h>

#include <cstdint>

// Exynos4 FIMC mem-to-mem jobs on multi-planar DMABUF queues.
namespace fimc_m2m {

constexpr int kMaxVideoNodes = 32;

int Ioctl(int fd, unsigned long request, void* arg);

// Opens the FIMC m2m node with the highest index below |index| and stores its index there.
// Returns the fd, owned by the caller, or -1 when there is none left.
int OpenNextNode(int& index);

// Fails when the driver adjusts the format, which would scale, crop or mis-stride the buffer.
// |pitch| 0 accepts the pitch of the driver.
bool SetFormat(int fd, v4l2_buf_type type, uint32_t fourcc, uint32_t width, uint32_t height,
               uint32_t num_planes, uint32_t pitch = 0);

// Requests up to |count| buffers, stores the granted number there and starts streaming.
bool StartQueue(int fd, v4l2_buf_type type, uint32_t& count);

// Queues both buffers and waits for the job. After a failure the driver may still own them, so
// the fd must be closed.
bool RunJob(int fd, v4l2_buffer& src, v4l2_buffer& dst);

}  // namespace fimc_m2m
