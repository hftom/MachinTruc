# MachinTruc

**Video editing at the speed of your GPU.**

MachinTruc is a free, non-linear video editor. Effects are computed by the graphics card
(OpenGL, with the [Movit](https://git.sesse.net/?p=movit) library), so you see the result right away.

![The MachinTruc window: timeline tracks, preview and the settings of an effect](docs/media/machintruc.png)

## Features

**Editing**
- Several video and audio tracks, with thumbnails and waveforms
- Several timelines, which can be placed inside one another
- Keyframe animation, undo/redo, automatic recovery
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
- H.264, HEVC or MPEG-2, at constant quality or constant bit rate, with a choice of encoder
  (NVENC included when your FFmpeg has it)
- The whole timeline, the marked zone, or from the playhead

The interface is available in English, French, Spanish, German, Italian and Brazilian Portuguese,
and follows the language of your system.

## Download

You need a graphics card with an up to date OpenGL driver.

Builds are on the [releases page](https://github.com/hftom/MachinTruc/releases).
On Linux, the AppImage is a single file, with nothing to install:

```sh
chmod +x MachinTruc-*.AppImage
./MachinTruc-*.AppImage
```

## Build from source

You need:

- a C++ compiler with OpenMP
- Qt 5 (with the OpenGL module)
- FFmpeg 6 or later (libavformat, libavcodec, libavutil, libavfilter, libswresample, libswscale)
- [Movit](https://git.sesse.net/?p=movit) and libepoxy
- SDL2, libexif
- X11 (on Linux)

On Debian and its derivatives:

```sh
sudo apt install build-essential pkg-config qtbase5-dev libqt5opengl5-dev \
    libmovit-dev libepoxy-dev libsdl2-dev libexif-dev libx11-dev \
    libavformat-dev libavcodec-dev libavutil-dev libavfilter-dev libswresample-dev libswscale-dev
```

Check that your distribution ships FFmpeg 6 or later. Then:

```sh
git clone https://github.com/hftom/MachinTruc
cd MachinTruc
mkdir build && cd build
qmake ..
make -j$(nproc)
./machintruc
```

If `qmake` is not the one of Qt 5, call it by its full path, for instance `/usr/lib/qt5/bin/qmake`.

### AppImage

With Docker installed, this makes the AppImage in `packaging/appimage/out`:

```sh
packaging/appimage/build.sh
```

### Tests

```sh
tests/runtests                      # everything (takes a few minutes)
tests/runtests -suite TestAudio     # one suite
```

If FFmpeg was built apart, set `FFMPEG_PREFIX` to where it is installed.

## Contributing

[Bug reports](https://github.com/hftom/MachinTruc/issues), suggestions and translations are welcome.

## License

MachinTruc is free software, licensed under the GNU GPL v2.

Author: Christophe Thommeret <hftom@free.fr>
