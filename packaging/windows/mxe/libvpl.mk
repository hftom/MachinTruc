# This file is part of MXE. See LICENSE.md for licensing information.

PKG             := libvpl
$(PKG)_WEBSITE  := https://github.com/intel/libvpl
$(PKG)_IGNORE   :=
$(PKG)_VERSION  := 2.10.2
$(PKG)_CHECKSUM := ad956ea7ecf14614325f59dfb44cc5ba08e2fcac373342d61c7db152ac651253
$(PKG)_SUBDIR   := libvpl-2.10.2
$(PKG)_FILE     := libvpl-2.10.2.tar.gz
$(PKG)_URL      := https://github.com/intel/libvpl/archive/refs/tags/v2.10.2.tar.gz
$(PKG)_DEPS     := cc

define $(PKG)_UPDATE
endef

# the dispatcher of Intel Quick Sync: the runtime comes with the Intel driver
define $(PKG)_BUILD
    cd '$(BUILD_DIR)' && '$(TARGET)-cmake' '$(SOURCE_DIR)' \
        -DBUILD_SHARED_LIBS=$(CMAKE_SHARED_BOOL) \
        -DBUILD_TOOLS=OFF \
        -DBUILD_EXAMPLES=OFF \
        -DBUILD_TESTS=OFF \
        -DINSTALL_EXAMPLE_CODE=OFF
    $(MAKE) -C '$(BUILD_DIR)' -j '$(JOBS)'
    $(MAKE) -C '$(BUILD_DIR)' -j 1 install
endef
