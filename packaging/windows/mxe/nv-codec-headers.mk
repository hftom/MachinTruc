# This file is part of MXE. See LICENSE.md for licensing information.

PKG             := nv-codec-headers
$(PKG)_WEBSITE  := https://github.com/FFmpeg/nv-codec-headers
$(PKG)_IGNORE   :=
$(PKG)_VERSION  := 12.1.14.0
$(PKG)_CHECKSUM := 62b30ab37e4e9be0d0c5b37b8fee4b094e38e570984d56e1135a6b6c2c164c9f
$(PKG)_SUBDIR   := nv-codec-headers-$($(PKG)_VERSION)
$(PKG)_FILE     := nv-codec-headers-$($(PKG)_VERSION).tar.gz
$(PKG)_URL      := https://github.com/FFmpeg/nv-codec-headers/releases/download/n$($(PKG)_VERSION)/$($(PKG)_FILE)
$(PKG)_DEPS     := cc

define $(PKG)_UPDATE
endef

# headers only: the NVIDIA driver is loaded at run time
define $(PKG)_BUILD
    $(MAKE) -C '$(SOURCE_DIR)' PREFIX='$(PREFIX)/$(TARGET)' install
endef
