# This file is part of MXE. See LICENSE.md for licensing information.

PKG             := movit
$(PKG)_WEBSITE  := https://movit.sesse.net/
$(PKG)_IGNORE   :=
$(PKG)_VERSION  := 1.6.3
$(PKG)_SUBDIR   := $(PKG)-$($(PKG)_VERSION)
$(PKG)_FILE     := $(PKG)-$($(PKG)_VERSION).tar.gz
$(PKG)_CHECKSUM := eb19f109ec99d6050de5267d059c7b351d3d5e39c77d43ca348a95f474a99498
$(PKG)_URL      := https://movit.sesse.net/$($(PKG)_FILE)
$(PKG)_DEPS     := cc libepoxy sdl2 libpng eigen fftw

define $(PKG)_UPDATE
endef

# autoreconf and not autogen.sh, which also runs configure, for the machine of the build
define $(PKG)_BUILD
    cd '$(SOURCE_DIR)' && autoreconf -fi
    cd '$(SOURCE_DIR)' && LDFLAGS="" ./configure $(MXE_CONFIGURE_OPTS)
    $(MAKE) -C '$(SOURCE_DIR)' -j '$(JOBS)' libmovit.la
    $(MAKE) -C '$(SOURCE_DIR)' -j 1 libmovit.la install
endef
