SOURCES = \
	vidstab/boxblur.c \
	vidstab/frameinfo.c \
	vidstab/vidstab.c \
	vidstab/localmotion2transform.c \
	vidstab/motiondetect.c \
	vidstab/motiondetect_opt.c \
	vidstab/serialize.c \
	vidstab/transform.c \
	vidstab/transformfixedpoint.c \
	#vidstab/transformfloat.c \
	vidstab/transformtype.c \
	vidstab/vsvector.c \
	\
	engine/bufferpool.cpp \
	engine/util.cpp \
	engine/parameter.cpp \
	engine/filter.cpp \
	engine/filtercollection.cpp \
	engine/stabilizecollection.cpp \
	engine/profile.cpp \
	engine/frame.cpp \
	engine/source.cpp \
	engine/cut.cpp \
	engine/clip.cpp \
	engine/timemap.cpp \
	engine/sampler.cpp \
	engine/scene.cpp \
	engine/sceneplayer.cpp \
	engine/composer.cpp \
	engine/track.cpp \
	engine/glworkcontext.cpp \
	engine/textureblit.cpp \
	engine/flowinterpolator.cpp \
	engine/metronom.cpp \
	engine/glresource.cpp \
	engine/movitchain.cpp \
	engine/transition.cpp \
	engine/thumbnailer.cpp \
	engine/playbackbuffer.cpp \
	\
	input/ffdecoder.cpp \
	input/input_ff.cpp \
	input/varispeed.cpp \
	input/input_image.cpp \
	input/input_glsl.cpp \
	input/input_timeline.cpp \
	\
	output/common_ff.cpp \
	output/output_ff.cpp \
	\
	audioout/ao_sdl.cpp \
	\
	vfx/movitbackground.cpp \
	vfx/glchecker.cpp \
	vfx/gltest.cpp \
	vfx/glfilter.cpp \
	vfx/glmix.cpp \
	vfx/glpush.cpp \
	vfx/glcover.cpp \
	vfx/glwipe.cpp \
	vfx/glcrosszoom.cpp \
	vfx/glfrostedglass.cpp \
	vfx/glhardcut.cpp \
	vfx/gloverlay.cpp \
	vfx/glsaturation.cpp \
	vfx/glvignette.cpp \
	vfx/gloldfilm.cpp \
	vfx/glrainonglass.cpp \
	vfx/glsnow.cpp \
	vfx/glblur.cpp \
	vfx/gllensblur.cpp \
	vfx/glglow.cpp \
	vfx/gldeconvolutionsharpen.cpp \
	vfx/glwater.cpp \
	vfx/glliftgammagain.cpp \
	vfx/glresize.cpp \
	vfx/glnormalizesar.cpp \
	vfx/glpadding.cpp \
	vfx/glcrop.cpp \
	vfx/glcut.cpp \
	vfx/gledge.cpp \
	vfx/glopacity.cpp \
	vfx/glsharpen.cpp \
	vfx/gldiffusion.cpp \
	vfx/glsize.cpp \
	vfx/gldropshadow.cpp \
	vfx/glpixelize.cpp \
	vfx/glsoftborder.cpp \
	vfx/glborder.cpp \
	vfx/glbackgroundcolor.cpp \
	vfx/glorientation.cpp \
	vfx/glwhitebalance.cpp \
	vfx/gldefish.cpp \
	vfx/glnoise.cpp \
	vfx/gltext.cpp \
	vfx/titleeffect.cpp \
	vfx/glcredits.cpp \
	vfx/glsubtitles.cpp \
	vfx/glshape.cpp \
	vfx/overlaytext.cpp \
	vfx/titlerenderer.cpp \
	vfx/textdraw.cpp \
	vfx/subtitles.cpp \
	engine/audioanalysis.cpp \
	engine/thumbstrip.cpp \
	vfx/glvideotext.cpp \
	vfx/glflames.cpp \
	vfx/gllut.cpp \
	vfx/glcurves.cpp \
	vfx/glchromakey.cpp \
	vfx/cubelut.cpp \
	vfx/glcustom.cpp \
	vfx/gldenoise.cpp \
	vfx/glstabilize.cpp \
	vfx/glfadeoutin.cpp \
	vfx/glzoomin.cpp \
	vfx/glcontrast.cpp \
	vfx/glmirror.cpp \
	vfx/glkaleidoscope.cpp \
	vfx/gldistort.cpp \
	vfx/glhanddrawing.cpp \
	vfx/glmask.cpp \
	vfx/glpanzoom.cpp \
	\
	videoout/videowidget.cpp

HEADERS = \
	engine/bufferpool.h \
	engine/filter.h \
	engine/filtercollection.h \
	engine/stabilizecollection.h \
	engine/profile.h \
	engine/frame.h \
	engine/source.h \
	engine/cut.h \
	engine/clip.h \
	engine/timemap.h \
	engine/scene.h \
	engine/sceneplayer.h \
	engine/sampler.h \
	engine/composer.h \
	engine/track.h \
	engine/glworkcontext.h \
	engine/textureblit.h \
	engine/metronom.h \
	engine/glresource.h \
	engine/movitchain.h \
	engine/flowinterpolator.h \
	engine/transition.h \
	engine/thumbnailer.h \
	engine/playbackbuffer.h \
	\
	input/input.h \
	input/ffdecoder.h \
	input/input_ff.h \
	input/varispeed.h \
	input/input_image.h \
	input/input_glsl.h \
	input/input_timeline.h \
	\
	output/common_ff.h \
	output/output_ff.h \
	\
	audioout/ao_sdl.h \
	audioout/audiometer.h \
	\
	afx/audiofilter.h \
	afx/audiostate.h \
	afx/audiolimiter.h \
	afx/audiocompressor.h \
	afx/spectrum.h \
	afx/audioequalizer.h \
	afx/audionormalize.h \
	afx/audioanalyzedfilter.h \
	afx/audiodenoise.h \
	afx/audioducker.h \
	afx/audiogate.h \
	afx/audiopassfilter.h \
	afx/audiohum.h \
	afx/audiodeesser.h \
	afx/audiopeaklimiter.h \
	afx/audiopan.h \
	afx/audiochannels.h \
	afx/audioecho.h \
	afx/audioreverb.h \
	afx/audiomodulation.h \
	afx/audiodistortion.h \
	afx/audiotremolo.h \
	afx/audiorobot.h \
	afx/audioradio.h \
	afx/audiopitch.h \
	afx/audiodsp.h \
	engine/audioanalysis.h \
	engine/thumbstrip.h \
	input/rotation.h \
	afx/audiocopy.h \
	afx/audiomix.h \
	afx/audiovolume.h \
	afx/audiocrossfade.h \
	afx/audiohardcut.h \
	\
	vfx/movitbackground.h \
	vfx/glchecker.h \
	vfx/gltest.h \
	vfx/glfilter.h \
	vfx/glmix.h \
	vfx/glpush.h \
	vfx/glcover.h \
	vfx/glwipe.h \
	vfx/glcrosszoom.h \
	vfx/glfrostedglass.h \
	vfx/glhardcut.h \
	vfx/gloverlay.h \
	vfx/glsaturation.h \
	vfx/glvignette.h \
	vfx/gloldfilm.h \
	vfx/glrainonglass.h \
	vfx/glsnow.h \
	vfx/glblur.h \
	vfx/gllensblur.h \
	vfx/glglow.h \
	vfx/gldeconvolutionsharpen.h \
	vfx/glwater.h \
	vfx/glliftgammagain.h \
	vfx/glresize.h \
	vfx/glnormalizesar.h \
	vfx/glpadding.h \
	vfx/glcrop.h \
	vfx/glcut.h \
	vfx/gledge.h \
	vfx/glopacity.h \
	vfx/glsharpen.h \
	vfx/gldiffusion.h \
	vfx/glsize.h \
	vfx/gldropshadow.h \
	vfx/glpixelize.h \
	vfx/glsoftborder.h \
	vfx/glborder.h \
	vfx/glbackgroundcolor.h \
	vfx/glorientation.h \
	vfx/glwhitebalance.h \
	vfx/gldefish.h \
	vfx/glnoise.h \
	vfx/gltext.h \
	vfx/titleeffect.h \
	vfx/glcredits.h \
	vfx/glsubtitles.h \
	vfx/glshape.h \
	vfx/overlaytext.h \
	vfx/overlayanim.h \
	vfx/titlerenderer.h \
	vfx/textdraw.h \
	vfx/subtitles.h \
	vfx/glvideotext.h \
	vfx/glflames.h \
	vfx/gllut.h \
	vfx/glcurves.h \
	vfx/curves.h \
	vfx/glchromakey.h \
	vfx/cubelut.h \
	vfx/glcustom.h \
	vfx/gldenoise.h \
	vfx/glstabilize.h \
	vfx/glfadeoutin.h \
	vfx/glzoomin.h \
	vfx/glcontrast.h \
	vfx/glmirror.h \
	vfx/glkaleidoscope.h \
	vfx/gldistort.h \
	vfx/glhanddrawing.h \
	vfx/glmask.h \
	vfx/virtualsizeeffect.h \
	vfx/glpanzoom.h \
	\
	videoout/videowidget.h

TEMPLATE = lib

QT += opengl
greaterThan(QT_MAJOR_VERSION, 5): QT += openglwidgets
QT += concurrent

greaterThan(QT_MAJOR_VERSION, 5): CONFIG += c++17
else: CONFIG += c++11
CONFIG += staticlib

CONFIG += link_pkgconfig
PKGCONFIG += movit
PKGCONFIG += libavformat libavcodec libavutil libswresample libswscale libavfilter
PKGCONFIG += sdl2
PKGCONFIG += libexif
QMAKE_CXXFLAGS += -fopenmp
QMAKE_CFLAGS += -fopenmp -O3
QMAKE_LFLAGS += -fopenmp

unix {
	PKGCONFIG += x11
}

DEFINES += MOVIT_SHADERDIR=\\\"$$system(pkg-config --variable=shaderdir movit)\\\"

# ffmpeg
DEFINES += __STDC_CONSTANT_MACROS
