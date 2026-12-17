# The build environment of the Windows version: MXE, a cross compiler and the libraries of the program, all
# static, so that the result is a single .exe. MXE is pinned to a commit, hence the versions of the compiler and of
# the libraries it builds, and the sources are checked against their checksums. Debian only follows its major version.
FROM debian:12

ENV DEBIAN_FRONTEND=noninteractive

# IPv4 only, as IPv6 does not work from here and the system tries it first
RUN printf '%s\n' 'Acquire::ForceIPv4 "true";' > /etc/apt/apt.conf.d/99local

# what MXE asks for (docs/index.html, requirements)
RUN apt-get update && apt-get install -y --no-install-recommends \
		autoconf automake autopoint bash bison bzip2 ca-certificates clang file flex g++ g++-multilib gettext git \
		gperf intltool libc6-dev-i386 libclang-dev libgdk-pixbuf-2.0-dev libltdl-dev libgl-dev libpcre2-dev \
		libssl-dev libtool-bin libxml-parser-perl llvm-dev lzip make openssl p7zip-full patch perl pkg-config \
		python3 python3-mako python3-yaml python3-packaging python3-pkg-resources python3-setuptools \
		python-is-python3 ruby sed sqlite3 unzip wget xz-utils \
	&& rm -rf /var/lib/apt/lists/* \
	&& echo 'prefer-family = IPv4' >> /etc/wgetrc

ARG MXE_COMMIT=5dc0833c8bfdfffb6c87e2e653636979dd3a888e
RUN git init -q /opt/mxe && cd /opt/mxe \
	&& git fetch -q -4 --depth 1 https://github.com/mxe/mxe.git ${MXE_COMMIT} \
	&& git checkout -q FETCH_HEAD \
	&& printf '%s\n' \
		'MXE_TARGETS := x86_64-w64-mingw32.static' \
		'MXE_USE_CCACHE :=' \
		'override MXE_PLUGIN_DIRS += /opt/machintruc-mxe' > settings.mk

# the compiler and the libraries which come from MXE as they are: long to build, and seldom to be built again
RUN cd /opt/mxe && make -j2 JOBS="$(nproc)" cc qtbase sdl2 libepoxy eigen fftw libpng libexif zlib bzip2 x264 x265

# our recipes, in mxe/: a change there rebuilds only what follows
COPY mxe /opt/machintruc-mxe
RUN cd /opt/mxe && make JOBS="$(nproc)" ffmpeg movit \
	&& rm -rf pkg tmp-* log \
	&& nm usr/x86_64-w64-mingw32.static/lib/libavcodec.a > /tmp/symbols \
	&& for e in libx264 libx265 h264_nvenc hevc_nvenc h264_qsv hevc_qsv h264_amf hevc_amf; do \
		grep -q " ff_${e}_encoder\$" /tmp/symbols || { echo "FFmpeg lacks the encoder $e"; exit 1; }; \
	done \
	&& rm /tmp/symbols
