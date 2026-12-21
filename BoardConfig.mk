#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

USES_DEVICE_SAMSUNG_I9100_MAINLINE := true

# Inherit from mainline/common
include device/mainline/common/BoardConfigMainlineCommon.mk

# A/B
AB_OTA_UPDATER := false

# Architecture
TARGET_ARCH := arm
TARGET_ARCH_VARIANT := armv7-a-neon
TARGET_CPU_ABI := armeabi-v7a
TARGET_CPU_ABI2 := armeabi
TARGET_CPU_VARIANT := cortex-a9

# Boot parameters
BOARD_KERNEL_CMDLINE := \
    $(filter-out androidboot.boot_devices=%,$(MAINLINE_COMMON_ANDROIDBOOT_PARAMS)) \
    $(MAINLINE_COMMON_KERNEL_PARAMS) \
    androidboot.boot_devices=soc/12530000.mmc \
    androidboot.hardware=i9100_mainline \
    androidboot.verifiedbootstate=orange \
    console=ttySAC2,115200n8 \
    fbcon=logo-count:1,logo-pos:center \
    loglevel=5 \
    panic=5 \
    s3c2410_wdt.tmr_atboot=1 \
    s3c2410_wdt.tmr_margin=10 \
    vt.global_cursor_default=0

# Filesystem
TARGET_USERIMAGES_SPARSE_EXT_DISABLED := true
TARGET_USERIMAGES_USE_EXT4 := true
TARGET_USERIMAGES_USE_F2FS := true

# Partitions
BOARD_FLASH_BLOCK_SIZE := 4096
BOARD_USES_METADATA_PARTITION := true
BOARD_SYSTEMIMAGE_EXTFS_INODE_COUNT := -1
BOARD_SYSTEMIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_SYSTEMIMAGE_PARTITION_RESERVED_SIZE := 67108864
BOARD_VENDORIMAGE_EXTFS_INODE_COUNT := -1
BOARD_VENDORIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_VENDORIMAGE_PARTITION_RESERVED_SIZE := 67108864
TARGET_COPY_OUT_VENDOR := vendor

# SELinux
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor

# Platform
TARGET_BOARD_PLATFORM := exynos4

# Ramdisk
BOARD_RAMDISK_USE_LZ4 := true

# Recovery
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/configs/fstab.i9100_mainline
TARGET_RECOVERY_PIXEL_FORMAT := BGRX_8888
