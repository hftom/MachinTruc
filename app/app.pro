TEMPLATE = app

QT += opengl
greaterThan(QT_MAJOR_VERSION, 5): QT += openglwidgets
QT += xml

include( sources.pri )

SOURCES += main.cpp

TARGET = ../machintruc

INCLUDEPATH += ../core
DEPENDPATH += ../core

unix {
	LIBS += ../core/libcore.a
	PRE_TARGETDEPS += ../core/libcore.a
	RESOURCES = resources_unix.qrc
}

win32 {
	LIBS += ../core/release/libcore.a
	PRE_TARGETDEPS += ../core/release/libcore.a
	RC_ICONS += machintruc.ico
	RESOURCES = resources_win.qrc
}

greaterThan(QT_MAJOR_VERSION, 5): CONFIG += c++17
else: CONFIG += c++11

CONFIG += link_pkgconfig
PKGCONFIG += movit
PKGCONFIG += libavformat libavcodec libavutil libswresample libswscale libavfilter
PKGCONFIG += sdl2
PKGCONFIG += libexif
QMAKE_CXXFLAGS += -fopenmp
QMAKE_CFLAGS += -fopenmp
QMAKE_LFLAGS += -fopenmp

unix {
	PKGCONFIG += x11
	# a FFmpeg out of the system folders (PKG_CONFIG_PATH): the program must know where to find it when it runs
	FFMPEGLIBDIR = $$system(pkg-config --variable=libdir libavformat)
	!isEmpty(FFMPEGLIBDIR):!contains(FFMPEGLIBDIR, "^(/usr)?/lib.*") {
		QMAKE_RPATHDIR += $$FFMPEGLIBDIR
	}
}

# ffmpeg
DEFINES += __STDC_CONSTANT_MACROS
