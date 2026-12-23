# Built in build/tests by runtests, against the library of the main build.
QT += testlib
QT += opengl
greaterThan(QT_MAJOR_VERSION, 5): QT += openglwidgets
QT += xml
QT += concurrent

TARGET = tests

TEMPLATE = app

SOURCES = main.cpp \
	testinputff.cpp \
	testoutputff.cpp \
	testaudio.cpp \
	testformats.cpp \
	testtitles.cpp \
	testpresets.cpp \
	testproject.cpp \
	testtimeline.cpp \
	testtimemap.cpp \
	testeffects.cpp \
	teststabilize.cpp \
	testapplication.cpp \
	testwindow.cpp \
	testediting.cpp \
	testsources.cpp \
	testinterface.cpp \
	testplayback.cpp \
	testtimelines.cpp \
	testflow.cpp

HEADERS = AutoTest.h \
	testutil.h \
	testinputff.h \
	testoutputff.h \
	testaudio.h \
	testformats.h \
	testtitles.h \
	testpresets.h \
	testproject.h \
	testtimeline.h \
	testtimemap.h \
	testeffects.h \
	teststabilize.h \
	testapplication.h \
	testwindow.h \
	testediting.h \
	testsources.h \
	testinterface.h \
	testplayback.h \
	testtimelines.h \
	testflow.h

# the whole application, to open its main window
include( ../app/sources.pri )

# the shaders and translations
RESOURCES = ../app/resources_unix.qrc

INCLUDEPATH += ../core ../app
DEPENDPATH += ../core ../app
LIBS += $$OUT_PWD/../core/libcore.a
PRE_TARGETDEPS += $$OUT_PWD/../core/libcore.a

greaterThan(QT_MAJOR_VERSION, 5): CONFIG += c++17
else: CONFIG += c++11

# the tests of the interface look at private members
QMAKE_CXXFLAGS += -fno-access-control
CONFIG += debug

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
}

DEFINES += MOVIT_SHADERDIR=\\\"$$system(pkg-config --variable=shaderdir movit)\\\"
DEFINES += TESTDIR=\\\"$$PWD\\\"

# ffmpeg
DEFINES += __STDC_CONSTANT_MACROS
