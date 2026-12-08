// The main window shared by the tests of the interface, never shown on screen.
//
// Private members are used directly: the tests are built with
// -fno-access-control.
#ifndef TESTWINDOW_H
#define TESTWINDOW_H

// movit and epoxy before any Qt OpenGL header
#include <epoxy/gl.h>

#include <QStringList>

#include "gui/topwindow.h"
#include "gui/mimetypes.h"
#include "timeline/clipviewitem.h"
#include "timeline/cursorviewitem.h"



// in microseconds
static const double SECONDS = 1000000.0;



namespace TestWindow
{
	// false without an OpenGL display
	bool available();
	// The tests run on the desktop of the user: they must open no window. Any
	// dialog or menu showing up is closed at once, and told here.
	QStringList unexpectedWindows();
	TopWindow* get();
	// an empty project, in timeline mode
	void reset();

	// a source of the given duration, made of test.mp4
	Source* addSource( const QString &name, double seconds, double fps = 25 );
	// times in seconds
	Clip* addClip( Source *source, int track, double position, double length, double fileStart = 0 );
	ClipViewItem* view( Clip *clip );
	// "position+length(start in the file)" of the clips of a track
	QString layout( int track );
	// whether what is drawn is what the engine has
	bool viewsAgree();

	// drag a clip by seconds; edge: 0 its middle, 1 its start, 2 its end;
	// toTrack, if not -1, is the track the mouse ends on
	void drag( Clip *clip, int edge, double seconds, Qt::KeyboardModifiers modifiers = Qt::NoModifier, int toTrack = -1 );
	void select( Clip *clip, bool more = false );
	void pressDelete( Qt::KeyboardModifiers modifiers = Qt::NoModifier );
	void selectSource( Source *source );

	// open a project, answering for the thumbnailer which isn't running
	bool load( const QString &file, bool backup = false );
}

#endif // TESTWINDOW_H
