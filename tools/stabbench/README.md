# Bench of the stabilization

What was measured to decide what to change in the stabilization, with a ground truth: a camera
shake which is known exactly is applied to a scene (a still picture, or real footage), and the
vidstab embedded in MachinTruc is run on it as the application does (shakiness 10, accuracy 15).

    make                                  # gen: makes the shaken frames; vsrun: the embedded vidstab
    ./gen scene.raw 1536 864 1 1280 720 500 25 1100 6 0.5 0.4 1.0 5 f.raw f.truth 2
    ./vsrun f.raw 1280 720 500 25 f.txt
    python3 score.py f.truth f.txt        # error of the estimated motion against the truth
    python3 smoothscore.py f.truth f.txt  # what is left of the shake, and of the intended motion

    ./shakeclip.sh video.mkv 10 12        # real footage with an injected shake
    python3 evalreal2.py <name>           # shake left and distortion of the smoothers
    python3 adaptive.py <name>            # a smoother which follows the speed of the pan
    python3 resample.py                   # bilinear, Catmull-Rom and Mitchell against Lanczos (needs frame.raw)

    ./vsrun2 grey.raw 1280 720 N 30 est.txt 0.25 0.5 1 2   # the transforms for several smoothing windows (s)
    ffmpeg -i clip -pix_fmt rgb24 -f rawvideo - | ./warp 1280 720 est.txt 7 1 | ffmpeg -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 30 -i - out.mp4
                                          # renders them, as the shader does (column 7: the second window; last argument 0: bilinear, 1: bicubic)

Frames are raw 8-bit grey; nothing is kept besides the results, a clip of 12 s being 300 to 800 MB.

## Results

- The motion estimated by vidstab is accurate: 0.2 px rms of error with noise or moving objects, up
  to 0.5-1 px with shakes of 22 px or 3 degrees. Given the exact motion instead, the Gaussian smoothing
  leaves the same shake: the estimation is not what limits the result.
- The Gaussian smoothing (0.25 s) removes the fast shake but keeps the slow sway, which no linear filter
  can tell from an intended pan. A longer window removes more of it and distorts the pans more; that
  is a choice, now a setting.
- L1 optimal paths with a crop window (Grundmann et al.) and a smoother whose width follows the speed
  of the pan were tried: no consistent gain (the adaptive one is 17-21% better on two clips, equal on
  two, 18% worse on a fourth), so not used.
- Resampling: the bilinear filter of the texture keeps 54% of the fine detail of a Lanczos resampling
  when the picture is moved by a fraction of a pixel and zoomed, Catmull-Rom 84%.
