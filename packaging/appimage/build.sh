#!/bin/bash
# Makes MachinTruc-<version>-x86_64.AppImage in the "out" folder, in a Debian 11 container (needs Docker).
# The first run builds FFmpeg 6 in the image, which takes a while: the next ones go much faster.
set -e

here="$(dirname "$(readlink -f "$0")")"
repo="$(readlink -f "$here/../..")"

docker build -t machintruc-appimage "$here"
mkdir -p "$here/out"
docker run --rm \
	--user "$(id -u):$(id -g)" \
	-e VERSION="$(git -C "$repo" describe --always --dirty 2>/dev/null || echo unknown)" \
	-v "$repo":/src:ro -v "$here":/recipe:ro -v "$here/out":/out \
	machintruc-appimage bash /recipe/inside.sh
ls -la "$here/out"
