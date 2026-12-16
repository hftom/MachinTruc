#!/bin/bash
# Run in the container by build.sh: builds MachinTruc from /src (read only) and makes the AppImage in /out.
set -e

export PKG_CONFIG_PATH=/opt/ffmpeg6/lib/pkgconfig
export LD_LIBRARY_PATH=/opt/ffmpeg6/lib
export HOME=/tmp

mkdir -p /tmp/build && cd /tmp/build
qmake /src/MachinTruc.pro
make -j"$(( $(nproc) - 1 ))"

# what goes in the file
rm -rf /tmp/AppDir
mkdir -p /tmp/AppDir/usr/bin
cp /tmp/build/machintruc /tmp/AppDir/usr/bin/
# the shaders of movit, which the program looks for in /usr/share/movit of the system
mkdir -p /tmp/AppDir/usr/share
cp -r /usr/share/movit /tmp/AppDir/usr/share/

export QMAKE=/usr/lib/qt5/bin/qmake
export OUTPUT="/out/MachinTruc-${VERSION:-unknown}-x86_64.AppImage"
cd /tmp
linuxdeploy --appdir AppDir \
	--executable AppDir/usr/bin/machintruc \
	--desktop-file /recipe/machintruc.desktop \
	--icon-file /src/app/icons/machintruc.png --icon-filename machintruc \
	--plugin qt --output appimage
