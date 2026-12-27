#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

ifeq ($(USES_DEVICE_SAMSUNG_I9100_MAINLINE),true)
ifneq ($(wildcard $(TARGET_UBOOT_SOURCE)/Makefile),)

INSTALLED_UBOOT_TARGET := $(PRODUCT_OUT)/u-boot.bin

UBOOT_OUT := $(TARGET_OUT_INTERMEDIATES)/UBOOT_OBJ
UBOOT_CLANG_BIN := $(TARGET_KERNEL_CLANG_PATH)/bin
UBOOT_PREBUILT_TOOLS := $(BUILD_TOP)/prebuilts/build-tools/$(HOST_PREBUILT_TAG)/bin

UBOOT_MAKE := $(TOOLS_PATH_OVERRIDE) $(KERNEL_MAKE_CMD) \
    -C $(TARGET_UBOOT_SOURCE) \
    -j$(shell getconf _NPROCESSORS_ONLN) \
    O=$(abspath $(UBOOT_OUT)) \
    LLVM_IAS=1 \
    CC="$(UBOOT_CLANG_BIN)/clang --target=arm-linux-gnueabi" \
    LD=$(UBOOT_CLANG_BIN)/ld.lld \
    AR=$(UBOOT_CLANG_BIN)/llvm-ar \
    NM=$(UBOOT_CLANG_BIN)/llvm-nm \
    OBJCOPY=$(UBOOT_CLANG_BIN)/llvm-objcopy \
    OBJDUMP=$(UBOOT_CLANG_BIN)/llvm-objdump \
    READELF=$(UBOOT_CLANG_BIN)/llvm-readelf \
    STRIP=$(UBOOT_CLANG_BIN)/llvm-strip \
    HOSTCC=$(UBOOT_CLANG_BIN)/clang \
    HOSTLDFLAGS="-fuse-ld=lld --rtlib=compiler-rt" \
    LEX=$(UBOOT_PREBUILT_TOOLS)/flex \
    M4=$(UBOOT_PREBUILT_TOOLS)/m4 \
    YACC=$(UBOOT_PREBUILT_TOOLS)/bison

UBOOT_DISABLED_CONFIGS := \
    CONFIG_TOOLS_KWBIMAGE \
    CONFIG_TOOLS_LIBCRYPTO \
    CONFIG_TOOLS_MKEFICAPSULE

UBOOT_SOURCE_FILES := $(shell find $(TARGET_UBOOT_SOURCE) -name .git -prune -o -type f -print)
UBOOT_GIT_HEAD_LOG := $(wildcard $(TARGET_UBOOT_SOURCE)/.git/logs/HEAD)

$(INSTALLED_UBOOT_TARGET): $(UBOOT_SOURCE_FILES) $(UBOOT_GIT_HEAD_LOG)
	$(call pretty,"Target U-Boot image: $@")
	$(hide) mkdir -p $(UBOOT_OUT)
	$(UBOOT_MAKE) $(TARGET_UBOOT_CONFIG)
	$(hide) printf '# %s is not set\n' $(UBOOT_DISABLED_CONFIGS) >> $(UBOOT_OUT)/.config
	$(UBOOT_MAKE) olddefconfig
	$(UBOOT_MAKE) u-boot.bin
	$(hide) cp $(UBOOT_OUT)/u-boot.bin $@

.PHONY: u-boot
u-boot: $(INSTALLED_UBOOT_TARGET)

droidcore-unbundled: $(INSTALLED_UBOOT_TARGET)

endif # $(TARGET_UBOOT_SOURCE)/Makefile
endif # USES_DEVICE_SAMSUNG_I9100_MAINLINE
