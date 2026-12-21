#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

DEVICE_PATH := device/samsung/i9100_mainline

# Options set before mainline_common.mk
TARGET_ENABLE_FBKEYBOARD := false
TARGET_GRAPHICS_COMPOSER_HAL := drm_hwcomposer
TARGET_POWER_HAL := perfmgr-lineage

# APEX
OVERRIDE_PRODUCT_COMPRESSED_APEX := false

$(call soong_config_set,libinit,vendor_init_lib,//$(DEVICE_PATH):init_i9100_mainline)

# Inherit from mainline/common
$(call inherit-product, device/mainline/common/mainline_common.mk)

# Bootanimation
TARGET_SCREEN_WIDTH := 480
TARGET_SCREEN_HEIGHT := 800

# Dalvik heap
$(call inherit-product, frameworks/native/build/phone-xhdpi-1024-dalvik-heap.mk)

# Display
PRODUCT_AAPT_CONFIG := normal
PRODUCT_AAPT_PREF_CONFIG := hdpi

# Graphics
PRODUCT_VENDOR_PROPERTIES += \
    vendor.gralloc.device=/dev/dri/card1 \
    vendor.gralloc.scanout_linear=true \
    vendor.hwc.drm.scale_with_gpu=1 \
    vendor.hwc.drm.fimc_scale=1

# Memory
PRODUCT_SYSTEM_PROPERTIES += \
    ro.lmk.swap_compression_ratio=3 \
    ro.lmk.lowmem_min_oom_score=1001

# Timeouts
PRODUCT_VENDOR_PROPERTIES += \
    ro.hw_timeout_multiplier=2

# Go
PRODUCT_IS_GO := true

# Images
PRODUCT_BUILD_BOOT_IMAGE := false
PRODUCT_BUILD_RAMDISK_IMAGE := true
PRODUCT_BUILD_RECOVERY_IMAGE := true
PRODUCT_USE_DYNAMIC_PARTITION_SIZE := true

# Init
PRODUCT_PACKAGES += \
    fstab.i9100_mainline \
    fstab.i9100_mainline.ramdisk \
    init.i9100_mainline.rc \
    zram.rc

$(call soong_config_set,mainline_common_libinit,set_properties_from,devicetree)

$(call soong_config_set_bool,mainline_common_libinit,set_dalvik_heap,false)

# Kernel
PRODUCT_OTA_ENFORCE_VINTF_KERNEL_REQUIREMENTS := false

# Overlays
DEVICE_PACKAGE_OVERLAYS += \
    $(DEVICE_PATH)/overlays/overlay

# Scoped Storage
$(call inherit-product, $(SRC_TARGET_DIR)/product/emulated_storage.mk)

# Shipping API level
TARGET_FOLLOWS_LATEST_SHIPPING_API_LEVEL := true

# Soong namespaces
PRODUCT_SOONG_NAMESPACES += \
    $(DEVICE_PATH)

# VINTF
TARGET_FOLLOWS_LATEST_VINTF_TARGET_LEVEL := true

# Dexopt
PRODUCT_SYSTEM_SERVER_COMPILER_FILTER := speed
PRODUCT_DEX_PREOPT_DEFAULT_COMPILER_FILTER := speed
