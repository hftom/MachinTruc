# The build environment of the AppImage: an old enough system (Debian 11, glibc 2.31), so that the program
# runs on most of the Linux systems of today, with the FFmpeg 6 which MachinTruc needs.
FROM debian:11

ENV DEBIAN_FRONTEND=noninteractive

# Debian 11 is no longer maintained: its packages are in the archive, which is fast from here. IPv4 only, as IPv6
# does not work from here and the system tries it first. The archive's dates have expired: do not check them.
RUN printf '%s\n' \
		'deb http://archive.debian.org/debian bullseye main' \
		'deb http://archive.debian.org/debian bullseye-updates main' \
		'deb http://archive.debian.org/debian-security bullseye-security main' > /etc/apt/sources.list \
	&& printf '%s\n' 'Acquire::ForceIPv4 "true";' 'Acquire::Check-Valid-Until "false";' > /etc/apt/apt.conf.d/99local

RUN apt-get update && apt-get install -y --no-install-recommends \
		build-essential pkg-config nasm yasm curl ca-certificates xz-utils file patchelf desktop-file-utils \
		qtbase5-dev qttools5-dev-tools libqt5opengl5-dev \
		libmovit-dev libsdl2-dev libexif-dev libx264-dev libx265-dev libepoxy-dev libx11-dev \
	&& rm -rf /var/lib/apt/lists/*

# FFmpeg 6.1: Debian 11 has an older one
ARG FFMPEG_VERSION=6.1.1
RUN curl -4 -fsSL https://ffmpeg.org/releases/ffmpeg-${FFMPEG_VERSION}.tar.xz | tar -xJ -C /tmp \
	&& cd /tmp/ffmpeg-${FFMPEG_VERSION} \
	&& ./configure --prefix=/opt/ffmpeg6 --enable-shared --disable-static --enable-gpl --enable-libx264 --enable-libx265 \
		--disable-doc --disable-debug --disable-programs \
	&& make -j"$(( $(nproc) - 1 ))" && make install \
	&& rm -rf /tmp/ffmpeg-${FFMPEG_VERSION}

# the tools which gather the libraries and make the file
RUN mkdir -p /opt/linuxdeploy && cd /opt/linuxdeploy \
	&& curl -4 -fsSLO https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20250213-2/linuxdeploy-x86_64.AppImage \
	&& curl -4 -fsSLO https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage \
	&& curl -4 -fsSLO https://github.com/linuxdeploy/linuxdeploy-plugin-appimage/releases/download/continuous/linuxdeploy-plugin-appimage-x86_64.AppImage \
	&& chmod +x *.AppImage \
	&& ln -s linuxdeploy-x86_64.AppImage linuxdeploy \
	&& ln -s linuxdeploy-plugin-qt-x86_64.AppImage linuxdeploy-plugin-qt \
	&& ln -s linuxdeploy-plugin-appimage-x86_64.AppImage linuxdeploy-plugin-appimage

# no FUSE in a container: the AppImages unpack themselves to run
ENV APPIMAGE_EXTRACT_AND_RUN=1 \
	PATH=/opt/linuxdeploy:$PATH
