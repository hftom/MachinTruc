# Built in build/tests by runtests, against the library of the main build.
QT += testlib
QT += opengl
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
	testproject.cpp \
	testtimeline.cpp \
	testeffects.cpp \
	\
	../app/gui/xmlizer.cpp \
	../app/gui/shadercollection.cpp

HEADERS = AutoTest.h \
	testutil.h \
	testinputff.h \
	testoutputff.h \
	testaudio.h \
	testformats.h \
	testtitles.h \
	testproject.h \
	testtimeline.h \
	testeffects.h

# the shaders
RESOURCES = ../app/resources_unix.qrc

INCLUDEPATH += ../core ../app
DEPENDPATH += ../core ../app
LIBS += $$OUT_PWD/../core/libcore.a
PRE_TARGETDEPS += $$OUT_PWD/../core/libcore.a

CONFIG += c++11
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
