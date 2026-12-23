#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

DEVICE_PATH := device/samsung/i9100_mainline

# Options set before mainline_common.mk
TARGET_ENABLE_FBKEYBOARD := false
TARGET_GRAPHICS_COMPOSER_HAL := drm_hwcomposer
TARGET_MEDIA_C2_HAL := v4l2_codec2
TARGET_V4L2_CODEC2_USE_EXAMPLE_CONFIGURATION := false
TARGET_POWER_HAL := perfmgr-lineage
TARGET_RADIO_HAL := mainline

# APEX
OVERRIDE_PRODUCT_COMPRESSED_APEX := false

$(call soong_config_set,libinit,vendor_init_lib,//$(DEVICE_PATH):init_i9100_mainline)

# Inherit from mainline/common
$(call inherit-product, device/mainline/common/mainline_common.mk)

# Bootanimation
TARGET_SCREEN_WIDTH := 480
TARGET_SCREEN_HEIGHT := 800

# Camera
PRODUCT_PACKAGES += \
    android.hardware.camera.front.prebuilt.xml

PRODUCT_VENDOR_PROPERTIES += \
    vendor.camera.device.exynos4-fimc.enabled=false \
    vendor.camera.mbus_jpeg=false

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

$(call soong_config_set,drm_hwcomposer_upstream,layer_converter,//$(DEVICE_PATH):libhwc_fimc)
# /dev/video* is media:camera
$(call soong_config_set,drm_hwcomposer_upstream,apex_init_rc_extra_groups,camera)

# Memory
PRODUCT_SYSTEM_PROPERTIES += \
    ro.lmk.swap_compression_ratio=3 \
    ro.lmk.lowmem_min_oom_score=1001

# Timeouts
PRODUCT_VENDOR_PROPERTIES += \
    ro.hw_timeout_multiplier=2

# Media
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/media_codecs_performance.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_performance.xml \
    $(LOCAL_PATH)/configs/media_codecs.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs.xml

PRODUCT_VENDOR_PROPERTIES += \
    ro.vendor.v4l2_codec2.decoder.supported.h264=true \
    ro.vendor.v4l2_codec2.decoder.input_buffer_size_kb=2048 \
    ro.vendor.v4l2_codec2.decoder.h264_output_delay=20 \
    ro.vendor.v4l2_codec2.decode_concurrent_instances=2 \
    debug.stagefright.c2-poolmask=0xf50000

$(call soong_config_set,v4l2_codec2,tiled_converter,//$(DEVICE_PATH):libv4l2_codec2_fimc)

PRODUCT_PACKAGES += \
    linux_firmware_s5p-mfc-v5

# Audio
PRODUCT_PACKAGES += \
    alsa-ucm-conf-card-i9100 \
    alsa-ucm-conf-i9100-hifi

PRODUCT_COPY_FILES += \
    $(foreach f,configuration product_strategies stream_volumes default_stream_volumes, \
        $(LOCAL_PATH)/audio/policy/audio_policy_engine_$(f).xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_engine_$(f).xml)

# Keys
PRODUCT_PACKAGES += \
    gpio-keys.kl \
    tm2-touchkey.kl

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
    sensors.conf \
    init.recovery.i9100_mainline.rc \
    ueventd.i9100_mainline.rc \
    zram.rc

$(call soong_config_set,mainline_common_libinit,set_properties_from,devicetree)

$(call soong_config_set_bool,mainline_common_libinit,set_dalvik_heap,false)

# Kernel
PRODUCT_OTA_ENFORCE_VINTF_KERNEL_REQUIREMENTS := false

# Overlays
DEVICE_PACKAGE_OVERLAYS += \
    $(DEVICE_PATH)/overlays/overlay

# Radio
PRODUCT_VENDOR_PROPERTIES += \
    vendor.radio.modem_image=/dev/block/mmcblk0p8

# Wi-Fi
PRODUCT_PACKAGES += \
    com.android.hardware.wifi

$(call inherit-product, vendor/samsung/i9100_mainline/i9100_mainline-vendor.mk)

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
