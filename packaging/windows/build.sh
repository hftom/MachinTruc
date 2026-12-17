#!/bin/bash
# Makes MachinTruc-<version>-win64.exe in the "out" folder, in a container (needs Docker).
# The first run builds the cross compiler and the libraries in the image, which takes a long time and several
# GB of disk: the next ones only build MachinTruc.
# A successful build does not tell that the program works on Windows: it must be tried there. Wine only tells
# that it starts, and it has none of the hardware encoders.
set -e

here="$(dirname "$(readlink -f "$0")")"
repo="$(readlink -f "$here/../..")"

docker build -t machintruc-windows "$here"
mkdir -p "$here/out"
docker run --rm \
	--user "$(id -u):$(id -g)" \
	-e VERSION="$(git -C "$repo" describe --always --dirty 2>/dev/null || echo unknown)" \
	-v "$repo":/src:ro -v "$here":/recipe:ro -v "$here/out":/out \
	machintruc-windows bash /recipe/inside.sh
ls -la "$here/out"
