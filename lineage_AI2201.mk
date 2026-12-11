#
# Copyright (C) 2025 The LineageOS Project
#
# SPDX-License-Identifier: Apache-2.0
#

# Inherit from those products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Add common definitions for Qualcomm
$(call inherit-product, hardware/qcom-caf/common/common.mk)

# Inherit from device
$(call inherit-product, device/asus/AI2201/device.mk)

# Inherit some common LineageOS/crDroid stuff
$(call inherit-product, vendor/lineage/config/common_full_phone.mk)

# Boot animation
TARGET_SCREEN_WIDTH := 1080
TARGET_SCREEN_HEIGHT := 2448
TARGET_BOOT_ANIMATION_RES := 1080

PRODUCT_DEVICE := AI2201
PRODUCT_NAME := lineage_AI2201
PRODUCT_BRAND := asus
PRODUCT_MODEL := ASUS_AI2201
PRODUCT_MANUFACTURER := asus

PRODUCT_GMS_CLIENTID_BASE := android-asus

TARGET_BOARD_PLATFORM := taro
TARGET_BOOTLOADER_BOARD_NAME := taro

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="WW_AI2201-user 13 TKQ1.220807.001 33.0610.2810.177-0 release-keys" \
    BuildFingerprint=asus/WW_AI2201/ASUS_AI2201:13/TKQ1.220807.001/33.0610.2810.177-0:user/release-keys \
    DeviceName=ASUS_AI2201 \
    DeviceProduct=WW_AI2201 \
    SystemDevice=ASUS_AI2201 \
    SystemName=WW_AI2201

PRODUCT_PRODUCT_PROPERTIES += \
    ro.build.product=AI2201

# crDroid
CRDROID_MAINTAINER := Dev4Mod
TARGET_HAS_UDFPS := true
