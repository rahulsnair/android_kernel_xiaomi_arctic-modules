#
# Copyright (C) 2026 The LineageOS Project
# SPDX-License-Identifier: GPL-2.0-only
#
#
# Top-level adapter Makefile for LineageOS kernel.mk (TARGET_KERNEL_EXT_MODULES)
# Translates kernel.mk arguments (O, OUT_DIR, KERNEL_SRC, ARCH, CC, ...) into
# the BSP_* variables expected by Unisoc's module Makefiles and builds them in
# dependency order so KBUILD_EXTRA_SYMBOLS resolve cleanly.

BSP_KERNEL_OUT := $(abspath $(if $(O),$(O),$(if $(OUT_DIR),$(OUT_DIR),$(KERNEL_SRC))))
export BSP_KERNEL_PATH := $(BSP_KERNEL_OUT)
export BSP_MODULES_OUT := $(BSP_KERNEL_OUT)/ext_modules

export BSP_KERNEL_BUILD_CONFIG := build.config.gki.aarch64.arctic_
export BSP_KERNEL_VERSION := kernel5.15
export BSP_BOARD_ARCH := $(if $(ARCH),$(ARCH),arm64)
export BSP_BOARD_NAME := arctic
# Always "user", as the stock modules were built (ro.vendor.build.type=user), whatever
# Lineage's variant: userdebug turns on Unisoc debug code (Mali debug build, DRM writeback
# debug, camera raw dump via filp_open/kernel_read/kernel_write (not in the GKI KMI list),
# WCN without FLAG_WCN_USER, WLAN debug).
override BSP_BUILD_VARIANT := user
override TARGET_BUILD_VARIANT := user
export BSP_BUILD_VARIANT TARGET_BUILD_VARIANT

export BSP_MODULE_DISP_VERSION := ums9230
export BSP_EXTERNAL_PA := true

export BSP_BOARD_CAMERA_MODULE_ISP_VERSION := isp2.6
export BSP_BOARD_CAMERA_MODULE_ISP_ADAPT_VERSION := qogirl6
export BSP_BOARD_CAMERA_MODULE_CPP_VERSION := lite_r6p0
export BSP_BOARD_CAMERA_MODULE_CSI_VERSION := receiver_r3p1
export BSP_BOARD_CAMERA_MODULE_DVFS := qogirl6

export MALI_PLATFORM_NAME := qogirl6
export BSP_MODULE_GPU_VERSION := qogirl6
export MALI_USE_IPA := n

# Dependency-ordered list from build.config.gki.aarch64.arctic_userdebug
# (dmabufheap and camera flash/sensor placed before cam_sys so its
# KBUILD_EXTRA_SYMBOLS exist; sample, Cadence vdsp and nfc/SN4V (sec_nfc.ko, stock ships the
# in-tree nfc_i2c.ko instead) omitted).
EXT_MODULE_DIRS := \
	kernel5.15/gpu/natt \
	kernel5.15/microarray \
	kernel5.15/dmabufheap \
	kernel5.15/display/bias \
	kernel5.15/display/gsp \
	kernel5.15/display/dispc \
	kernel5.15/touchscreen/lct_tp \
	kernel5.15/touchscreen/xiaomi_touch \
	kernel5.15/touchscreen/novatek_nt36528a_spi \
	kernel5.15/touchscreen/td4160_spi \
	kernel5.15/touchscreen/chipone_icnl9916x_spi \
	common/camera/power \
	common/camera/flash/flash_drv \
	common/camera/flash/ocp8137 \
	common/camera/flash/ocp81375 \
	common/camera/flash/aw3641 \
	common/camera/sensor \
	common/camera/mmdvfs \
	common/camera/cam_sys \
	common/camera/cpp \
	common/camera/qvga/qvga_core \
	common/camera/qvga/cxt_gc6163b_i \
	common/camera/qvga/st_sc080cs_ii \
	common/camera/qvga/cxt_sp0821_iii \
	kernel5.15/wcn/bsp/unisoc_wcn_bsp \
	kernel5.15/wcn/fm/driver \
	kernel5.15/wcn/bluetooth/driver \
	kernel5.15/wcn/gnss/unisoc_gnss/gnss_common_ctl \
	kernel5.15/wcn/gnss/unisoc_gnss/gnss_dbg \
	kernel5.15/wcn/gnss/unisoc_gnss/gnss_pmnotify_ctl \
	kernel5.15/wcn/wlan/wlan_combo \
	kernel5.15/video/sprd-vpu \
	kernel5.15/video/sprd-vsp-power \
	kernel5.15/video/sprd-jpg \
	kernel5.15/audio/sprd_audio/audiomem \
	kernel5.15/audio/sprd_audio/agdsp_pd \
	kernel5.15/audio/sprd_audio/audiosipc \
	kernel5.15/audio/sprd_audio/audiodvfs \
	kernel5.15/audio/sprd_audio/audio_pipe \
	kernel5.15/audio/sprd_audio/audiodspdump \
	kernel5.15/audio/sprd_audio/audiocpboot \
	kernel5.15/audio/sprd_audio/mcdt/mcdt_r2p0 \
	kernel5.15/audio/sprd_audio/audiopipe \
	kernel5.15/audio/sprd_audio/usb_offload \
	kernel5.15/audio/sprd/codec/dummy-codec \
	kernel5.15/audio/sprd/codec/sprd/lct_audio_info \
	kernel5.15/audio/sprd/codec/sprd/fs1815cn \
	kernel5.15/audio/sprd/codec/sprd/aw87xxx \
	kernel5.15/audio/sprd/machine/sprd_card \
	kernel5.15/audio/sprd/platform/platform_routing \
	kernel5.15/audio/sprd/platform/dmaengine_pcm \
	kernel5.15/audio/sprd/platform/compr_2stage_dma \
	kernel5.15/audio/sprd/dai/vbc/v4/vbc_dai \
	kernel5.15/audio/sprd/dai/vbc/v4/fe_dai \
	kernel5.15/audio/sprd/codec/sprd/sc2730/codec \
	kernel5.15/audio/sprd/codec/sprd/sc2730/power \
	kernel5.15/audio/sprd/codec/sprd/sc2730/power_dev \
	kernel5.15/audio/sprd/codec/sprd/pdm_r2p0 \
	kernel5.15/input/fingerprints/fpc \
	kernel5.15/input/fingerprints/goodix \
	kernel5.15/input/fingerprints/silead \
	kernel5.15/input/simtray

.PHONY: all modules modules_install clean

all: modules

# Each dir also gets the Module.symvers of every dir built before it in this run
# (KBUILD_EXTRA_SYMBOLS, appended to by the per-dir Makefiles). The Unisoc
# Makefiles list only some of their providers (e.g. gnss_pmnotify_ctl needs
# gnss_delay_ctl from unisoc_gnss_common_ctl_all; the audio modules need
# lct_audio_info/aw87xxx/fs1815/audio_mem): before kernel 7098c511 the in-tree
# copies covered the gap. A dir's symvers is found by the <ko>/source -> <dir>
# link its Makefile creates. Files the dir's Makefile already names are left
# out: modpost aborts ("exported twice") when one symvers file is read twice.
modules modules_install clean:
	@set -e; \
	mkdir -p "$(BSP_MODULES_OUT)"; \
	extra=""; \
	for d in $(EXT_MODULE_DIRS); do \
		echo "== arctic-modules [$@]: $$d"; \
		pass=""; \
		for s in $$extra; do \
			n="$${s%/Module.symvers}"; n="$${n##*/}"; \
			grep -qF "/$$n/Module.symvers" "$(CURDIR)/$$d/Makefile" || pass="$$pass $$s"; \
		done; \
		KBUILD_EXTRA_SYMBOLS="$$pass" $(MAKE) -C "$(CURDIR)/$$d" $@; \
		for l in "$(BSP_MODULES_OUT)"/*/source; do \
			[ -L "$$l" ] && [ "$$(readlink "$$l")" = "$(CURDIR)/$$d" ] || continue; \
			s="$${l%/source}/Module.symvers"; \
			[ -f "$$s" ] && extra="$$extra $$s"; \
		done; \
	done
