#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

USES_DEVICE_SAMSUNG_I9100_MAINLINE := true

# Graphics
TARGET_MINIGBM_PLATFORM := generic

# Mesa
BOARD_MESA3D_GALLIUM_DRIVERS := lima

# Power HAL
TARGET_POWER_HAL := perfmgr-lineage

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

# Bringup
BOARD_KERNEL_CMDLINE += androidboot.serialconsole=0
BOARD_KERNEL_CMDLINE += androidboot.insecure_adb=1

# Display
TARGET_SCREEN_DENSITY := 240

# Filesystem
TARGET_USERIMAGES_SPARSE_EXT_DISABLED := true
TARGET_USERIMAGES_USE_EXT4 := true
TARGET_USERIMAGES_USE_F2FS := true

# Kernel
BOARD_KERNEL_IMAGE_NAME := zImage
TARGET_KERNEL_CONFIG := exynos_defconfig
TARGET_KERNEL_CONFIG_EXT := \
    kernel/mainline/configs/fragments/android-base-pre/common.config \
    kernel/configs/b/android-6.12/android-base.config \
    kernel/mainline/configs/fragments/android-base-conditional/CONFIG_ARM-y.config \
    kernel/mainline/configs/fragments/android-base-conditional/CONFIG_EXT4_FS-y.config \
    kernel/mainline/configs/fragments/android-base-conditional/CONFIG_F2FS_FS-y.config \
    kernel/mainline/configs/fragments/common.config \
    kernel/mainline/configs/fragments/y/fbcon.config \
    kernel/mainline/configs/fragments/n/go.config \
    $(DEVICE_PATH)/kconfigs/i9100.config \
    $(DEVICE_PATH)/kconfigs/fixups.config
TARGET_KERNEL_SOURCE := kernel/samsung/exynos4

# Kernel modules
BOARD_VENDOR_KERNEL_MODULES_LOAD := \
    brcmfmac \
    brcmfmac-wcc \
    cdc-acm \
    hci_uart \
    s5p-jpeg \
    s5p-mfc \
    st_accel_i2c

# OTA
TARGET_OTA_ASSERT_DEVICE := i9100_mainline
TARGET_RELEASETOOLS_EXTENSIONS := $(DEVICE_PATH)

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

# U-Boot
TARGET_UBOOT_CONFIG := trats_defconfig
TARGET_UBOOT_SOURCE := hardware/samsung/u-boot

# Wi-Fi
BOARD_KERNEL_CMDLINE += brcmfmac.feature_disable=8192
BOARD_WLAN_DEVICE := emulator
WIFI_DRIVER_FW_PATH_PARAM := "/dev/null"
WIFI_DRIVER_FW_PATH_STA := "/dev/null"
WIFI_DRIVER_FW_PATH_AP := "/dev/null"

# Vendor
include vendor/samsung/i9100_mainline/BoardConfigVendor.mk
