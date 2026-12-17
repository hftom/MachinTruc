# This file is part of MXE. See LICENSE.md for licensing information.
# Replaces the recipe of MXE: the FFmpeg of the AppImage, with only what MachinTruc needs. Its own decoders
# read the files; x264, x265 and the encoders of the graphics cards are added for the export.

PKG             := ffmpeg
$(PKG)_WEBSITE  := https://ffmpeg.org/
$(PKG)_IGNORE   :=
$(PKG)_VERSION  := 6.1.1
$(PKG)_CHECKSUM := 8684f4b00f94b85461884c3719382f1261f0d9eb3d59640a1f4ac0873616f968
$(PKG)_SUBDIR   := $(PKG)-$($(PKG)_VERSION)
$(PKG)_FILE     := $(PKG)-$($(PKG)_VERSION).tar.xz
$(PKG)_URL      := https://ffmpeg.org/releases/$($(PKG)_FILE)
$(PKG)_DEPS     := cc bzip2 zlib x264 x265 nv-codec-headers amf-headers libvpl $(BUILD)~nasm
# the patches of MXE are made for its own version
$(PKG)_PATCHES  :=

define $(PKG)_UPDATE
endef

define $(PKG)_BUILD
    cd '$(BUILD_DIR)' && '$(SOURCE_DIR)/configure' \
        --cross-prefix='$(TARGET)'- \
        --enable-cross-compile \
        --arch=$(firstword $(subst -, ,$(TARGET))) \
        --target-os=mingw32 \
        --prefix='$(PREFIX)/$(TARGET)' \
        --pkg-config-flags=--static \
        --enable-static --disable-shared \
        --disable-debug \
        --disable-doc \
        --disable-programs \
        --disable-autodetect \
        --disable-pthreads \
        --enable-w32threads \
        --enable-gpl \
        --enable-version3 \
        --enable-bzlib \
        --enable-zlib \
        --enable-libx264 \
        --enable-libx265 \
        --enable-ffnvcodec \
        --enable-nvenc \
        --enable-amf \
        --enable-libvpl
    $(MAKE) -C '$(BUILD_DIR)' -j '$(JOBS)'
    $(MAKE) -C '$(BUILD_DIR)' -j 1 install
endef
