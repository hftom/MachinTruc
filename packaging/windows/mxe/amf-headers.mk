# This file is part of MXE. See LICENSE.md for licensing information.

PKG             := amf-headers
$(PKG)_WEBSITE  := https://github.com/GPUOpen-LibrariesAndSDKs/AMF
$(PKG)_IGNORE   :=
$(PKG)_VERSION  := 1.4.33
$(PKG)_CHECKSUM := 5f4e5670f1fea6a38d381ff137b9ed88658311030b1bc4294472d41b736893b8
$(PKG)_SUBDIR   := amf-headers-v1.4.33
$(PKG)_FILE     := AMF-headers-v1.4.33.tar.gz
$(PKG)_URL      := https://github.com/GPUOpen-LibrariesAndSDKs/AMF/releases/download/v1.4.33/AMF-headers-v1.4.33.tar.gz
$(PKG)_DEPS     := cc

define $(PKG)_UPDATE
endef

# headers only: the AMD driver is loaded at run time
define $(PKG)_BUILD
    mkdir -p '$(PREFIX)/$(TARGET)/include/AMF'
    cp -r '$(SOURCE_DIR)/core' '$(SOURCE_DIR)/components' '$(PREFIX)/$(TARGET)/include/AMF/'
endef
