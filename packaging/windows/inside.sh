#!/bin/bash
# Run in the container by build.sh: builds MachinTruc from /src (read only) and puts the .exe in /out.
set -e

mxe=/opt/mxe/usr
target=x86_64-w64-mingw32.static
export PATH="$mxe/bin:$PATH"
export HOME=/tmp

mkdir -p /tmp/build && cd /tmp/build
"$mxe/$target/qt5/bin/qmake" /src/MachinTruc.pro
make -j"$(( $(nproc) - 1 ))"

exe=/tmp/build/app/machintruc.exe

# the program must only ask for the libraries of Windows: none of those which MXE has built
dlls=$("$target-objdump" -p "$exe" | sed -n 's/.*DLL Name: //p')
foreign=$(echo "$dlls" | grep -iE '^(lib|qt5|sdl|av|sw|postproc|zlib|z\.)' || true)
if [ -n "$foreign" ]; then
	echo "The .exe needs libraries which do not come with Windows:" $foreign >&2
	exit 1
fi
echo "DLLs used:" $dlls

cp "$exe" "/out/MachinTruc-${VERSION:-unknown}-win64.exe"
