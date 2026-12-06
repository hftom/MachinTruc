#!/bin/bash
# shakeclip.sh video start seconds : a clip of real footage, with and without a shake
# injected (known exactly), analysed by the vidstab embedded in MachinTruc.
# Files in work/<name>/: clean.txt, shaken.txt (what vsrun finds), shaken.truth (the shake).
set -e
video=$1; ss=$2; dur=$3; name=$(basename "$video" | sed 's/\.[^.]*$//')
bin=$(cd "$(dirname "$0")" && pwd); mkdir -p "work/$name"; cd "work/$name"
ffmpeg -nostdin -loglevel error -y -ss $ss -t $dur -i "$video" -vf "scale=1536:864:flags=bilinear,format=gray" -f rawvideo scene.raw
N=$(( $(stat -c %s scene.raw) / (1536*864) ))
# the clean viewport of the scene, and the same with a big slow tremor and a fast shake
$bin/gen scene.raw 1536 864 $N 1280 720 $N 50 0 0 0 0 0.0 1 clean.raw clean.truth 0
$bin/gen scene.raw 1536 864 $N 1280 720 $N 50 2000 12 1.0 0.8 0.0 7 shaken.raw shaken.truth 0
rm -f scene.raw
$bin/vsrun clean.raw 1280 720 $N 50 clean.txt; $bin/vsrun shaken.raw 1280 720 $N 50 shaken.txt
rm -f clean.raw shaken.raw
