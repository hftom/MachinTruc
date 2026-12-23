# MachinTruc

**Video editing at the speed of your GPU.**

MachinTruc is a free, non-linear video editor. Effects are computed by the graphics card
(OpenGL, with the [Movit](https://git.sesse.net/?p=movit) library), so you see the result right away.

![The MachinTruc window: timeline tracks, preview and the settings of an effect](https://machintruc.hftom.fr/media/machintruc.png)

## Features

**Editing**
- Several video and audio tracks, with thumbnails and waveforms
- Several timelines, which can be placed inside one another
- Keyframe animation, undo/redo, automatic recovery
- Slow motion, fast motion, reverse and speed ramps; the pictures of a slow clip can be mixed, or made
  from the motion between the pictures of the file (optical flow, on the GPU) for a smoother result
- Zoom in the preview to place texts and shapes precisely

**Video**
- More than 40 effects: color correction and grading, curves, 3D LUT, blurs, size and position,
  crop, stabilization, chroma key, fisheye correction, drop shadow…
- Procedural effects: rain on glass, snow, old film, flames, water…
- Transitions: crossfade, push, cover, wipe, frosted glass, cross zoom…
- Animated titles, rolling credits, SRT subtitles
- Ready-made compound effects (lower thirds, titles, badges…), and you can save your own
- Your own effects, written in GLSL from within the program

**Audio**
- Equalizer, voice compressor, loudness normalization, noise reduction, ducking, de-esser,
  limiter, reverb, pitch shift and more

**Monitoring**
- Histogram, waveform, RGB parade, vectorscope, audio spectrum, level meter with LUFS

**Export**
- H.264, HEVC or MPEG-2, at constant quality or constant bit rate, with a choice of encoder: the
  software ones, and the hardware ones your FFmpeg has and your machine can use (NVIDIA NVENC,
  Intel Quick Sync, AMD AMF, VAAPI on Linux); only the ones which work are listed
- The whole timeline, the marked zone, or from the playhead

The interface is available in English, French, Spanish, German, Italian and Brazilian Portuguese,
and follows the language of your system.

## Download

You need a graphics card with an up to date OpenGL driver.

Builds for **Linux** and **Windows** are on https://machintruc.hftom.fr


## Build from source

You need:

- a C++ compiler with OpenMP
- Qt 5.15, or Qt 6.2 or later (with the OpenGL module)
- FFmpeg 6 or later (libavformat, libavcodec, libavutil, libavfilter, libswresample, libswscale)
- [Movit](https://git.sesse.net/?p=movit) and libepoxy
- SDL2, libexif
- X11 (on Linux)

On Debian and its derivatives, with Qt 6:

```sh
sudo apt install build-essential pkg-config qt6-base-dev qmake6 libgl-dev \
    libmovit-dev libepoxy-dev libsdl2-dev libexif-dev libx11-dev \
    libavformat-dev libavcodec-dev libavutil-dev libavfilter-dev libswresample-dev libswscale-dev
```

or with Qt 5: `qtbase5-dev libqt5opengl5-dev` instead of `qt6-base-dev qmake6 libgl-dev`.

Check that your distribution ships FFmpeg 6 or later. Then:

```sh
git clone https://github.com/hftom/MachinTruc
cd MachinTruc
mkdir build && cd build
qmake6 ..          # qmake with Qt 5
make -j$(nproc)
./machintruc
```

If your system has several versions of Qt, call the `qmake` of the one you want by its full path, for instance
`/usr/lib/qt5/bin/qmake`.

### Tests

```sh
tests/runtests                      # everything (takes a few minutes)
tests/runtests -suite TestAudio     # one suite
```

The tests are built with the Qt of `build/` (the `qmake` which made its Makefile).
If FFmpeg was built apart, set `FFMPEG_PREFIX` to where it is installed.

## Contributing

[Bug reports](https://github.com/hftom/MachinTruc/issues), suggestions and translations are welcome.

## License

MachinTruc is free software, licensed under the GNU GPL v2.

Author: Christophe Thommeret <hftom@free.fr>
