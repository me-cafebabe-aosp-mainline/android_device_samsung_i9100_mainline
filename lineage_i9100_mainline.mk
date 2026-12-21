#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# Inherit from those products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Inherit some common Lineage stuff.
$(call inherit-product, vendor/lineage/config/common_full_go_phone.mk)

# Inherit from device
$(call inherit-product, device/samsung/i9100_mainline/device.mk)

PRODUCT_NAME := lineage_i9100_mainline
PRODUCT_DEVICE := i9100_mainline
PRODUCT_BRAND := samsung
PRODUCT_MANUFACTURER := samsung
PRODUCT_MODEL := GT-I9100
