#include "testwindow.h"

#include <QGraphicsSceneDragDropEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneWheelEvent>

#include "gui/projectclipspage.h"
#include "timeline/transitionviewitem.h"
#include "timeline/typeitem.h"

#include "testediting.h"

using namespace TestWindow;



namespace {

// track 0: [0,20] [20,40] [50,70]    track 1: [10,25] [60,80]
// each clip starts 100 s into a file of 300 s
struct Clips
{
	Clips() {
		source = addSource( "clips", 300 );
		a = addClip( source, 0, 0, 20, 100 );
		b = addClip( source, 0, 20, 20, 100 );
		c = addClip( source, 0, 50, 20, 100 );
		d = addClip( source, 1, 10, 15, 100 );
		e = addClip( source, 1, 60, 20, 100 );
	}
	Source *source;
	Clip *a, *b, *c, *d, *e;
};

const char *START0 = "0+20(100) 20+20(100) 50+20(100)";
const char *START1 = "10+15(100) 60+20(100)";

void undo() { get()->undoGroup.activeStack()->undo(); }
void redo() { get()->undoGroup.activeStack()->redo(); }

// moves a clip of the timeline, making a transition when it covers another one
void overlap( Clip *clip, int track, double position )
{
	get()->sampler->getCurrentScene()->move( clip, track, position * SECONDS, track );
	view( clip )->setGeometry( clip->position(), clip->length() );
	get()->timeline->updateTransitions( view( clip ), false );
}

double playhead() { return get()->timeline->cursor->x() * get()->timeline->zoom / SECONDS; }

void placeAt( double seconds ) { get()->timeline->moveCursor( seconds * SECONDS ); }

}

#define CHECK_LAYOUT( first, second ) \
	do { \
		QCOMPARE( layout( 0 ), QString( first ) ); \
		QCOMPARE( layout( 1 ), QString( second ) ); \
		QVERIFY( viewsAgree() ); \
	} while ( 0 )



void TestEditing::cleanup()
{
	if ( available() )
		QCOMPARE( unexpectedWindows().join( ", " ), QString() );
}



void TestEditing::init()
{
	if ( !available() )
		QSKIP( "no OpenGL display" );
	reset();
}



void TestEditing::deleteLeavesAGap()
{
	Clips t;
	select( t.a );
	pressDelete();
	CHECK_LAYOUT( "20+20(100) 50+20(100)", START1 );
	undo();
	CHECK_LAYOUT( START0, START1 );
}



void TestEditing::rippleDelete()
{
	Clips t;
	select( t.a );
	pressDelete( Qt::ShiftModifier );
	CHECK_LAYOUT( "0+20(100) 30+20(100)", START1 );
	undo();
	CHECK_LAYOUT( START0, START1 );
	redo();
	CHECK_LAYOUT( "0+20(100) 30+20(100)", START1 );
	undo();

	select( t.a );
	pressDelete( Qt::ShiftModifier | Qt::ControlModifier );
	CHECK_LAYOUT( "0+20(100) 30+20(100)", "10+15(100) 40+20(100)" );
	undo();

	// several clips, undone at once
	select( t.a );
	select( t.c, true );
	pressDelete( Qt::ShiftModifier );
	CHECK_LAYOUT( "0+20(100)", START1 );
	undo();
	CHECK_LAYOUT( START0, START1 );
}



void TestEditing::rippleTrim()
{
	Clips t;
	drag( t.a, 2, -5, Qt::ShiftModifier );
	CHECK_LAYOUT( "0+15(100) 15+20(100) 45+20(100)", START1 );
	undo();
	CHECK_LAYOUT( START0, START1 );

	drag( t.a, 2, 5, Qt::ShiftModifier );
	CHECK_LAYOUT( "0+25(100) 25+20(100) 55+20(100)", START1 );
	undo();

	// the start: the clip stays where it is
	drag( t.b, 1, 5, Qt::ShiftModifier );
	CHECK_LAYOUT( "0+20(100) 20+15(105) 45+20(100)", START1 );
	undo();

	drag( t.a, 2, -5, Qt::ShiftModifier | Qt::ControlModifier );
	CHECK_LAYOUT( "0+15(100) 15+20(100) 45+20(100)", "10+15(100) 55+20(100)" );
	undo();
	CHECK_LAYOUT( START0, START1 );
}



void TestEditing::rippleTrimKeepsTransitions()
{
	Clips t;
	overlap( t.b, 0, 18 );
	overlap( t.c, 0, 36 );
	QVERIFY( t.b->getTransition() && t.c->getTransition() );
	drag( t.b, 2, -6, Qt::ShiftModifier );
	QCOMPARE( layout( 0 ), QString( "0+20(100) 18+14(100) 30+20(100)" ) );
	QCOMPARE( t.b->getTransition()->length(), 2 * SECONDS );
	QCOMPARE( t.c->getTransition()->length(), 2 * SECONDS );
	QCOMPARE( view( t.c )->getTransition()->getPosition(), t.c->position() );

	// not shorter than its transitions
	drag( t.b, 2, -30, Qt::ShiftModifier );
	QCOMPARE( t.b->length(), 4 * SECONDS );
	undo();
	undo();
	QCOMPARE( layout( 0 ), QString( "0+20(100) 18+20(100) 36+20(100)" ) );

	// deleting between two transitions: neither a gap nor a new one
	select( t.b );
	pressDelete( Qt::ShiftModifier );
	QCOMPARE( layout( 0 ), QString( "0+20(100) 20+20(100)" ) );
	QVERIFY( !t.c->getTransition() );
	undo();
	QVERIFY( t.b->getTransition() && t.c->getTransition() );
	QVERIFY( viewsAgree() );
}



void TestEditing::moveAllTracks()
{
	Clips t;
	const Qt::KeyboardModifiers all = Qt::ShiftModifier | Qt::ControlModifier;
	drag( t.b, 0, 5, all );
	CHECK_LAYOUT( "0+20(100) 25+20(100) 55+20(100)", "10+15(100) 65+20(100)" );
	undo();
	CHECK_LAYOUT( START0, START1 );

	// to the left, no clip of another track is covered
	drag( t.c, 0, -45, all );
	QVERIFY( t.e->position() >= t.d->position() + t.d->length() );
	QVERIFY( !t.e->getTransition() );
	undo();

	drag( t.b, 0, 5, Qt::ShiftModifier );
	CHECK_LAYOUT( "0+20(100) 25+20(100) 55+20(100)", START1 );
	undo();
	drag( t.c, 0, 5 );
	CHECK_LAYOUT( "0+20(100) 20+20(100) 55+20(100)", START1 );
}



void TestEditing::moveAllTracksWithTransitions()
{
	// used to crash: the transition of a moved clip is removed while moving
	Clips t;
	overlap( t.b, 0, 18 );
	overlap( t.c, 0, 36 );
	drag( t.b, 0, 10, Qt::ShiftModifier | Qt::ControlModifier );
	QCOMPARE( layout( 0 ), QString( "0+20(100) 28+20(100) 46+20(100)" ) );
	QVERIFY( !t.b->getTransition() );
	QCOMPARE( view( t.c )->getTransition()->getPosition(), t.c->position() );
	undo();
	QVERIFY( t.b->getTransition() && view( t.b )->getTransition() );
	drag( t.b, 0, -3, Qt::ShiftModifier | Qt::ControlModifier );
	QCOMPARE( layout( 0 ), QString( "0+20(100) 15+20(100) 33+20(100)" ) );
	QVERIFY( viewsAgree() );
}



void TestEditing::rightClickDuringADrag()
{
	Clips t;
	ClipViewItem *item = view( t.b );
	QPointF from = item->mapToScene( item->rect().center() );
	item->lastTime = QDateTime::currentDateTime().addSecs( -10 );
	QGraphicsSceneMouseEvent press( QEvent::GraphicsSceneMousePress );
	press.setButtons( Qt::LeftButton );
	press.setButton( Qt::LeftButton );
	press.setScenePos( from );
	press.setPos( item->rect().center() );
	item->mousePressEvent( &press );
	auto move = [&]( double seconds ) {
		QGraphicsSceneMouseEvent event( QEvent::GraphicsSceneMouseMove );
		event.setButtons( Qt::LeftButton );
		event.setScenePos( from + QPointF( seconds * SECONDS / get()->timeline->zoom, 0 ) );
		item->mouseMoveEvent( &event );
	};
	move( 4 );
	QGraphicsSceneMouseEvent right( QEvent::GraphicsSceneMousePress );
	right.setButtons( Qt::LeftButton | Qt::RightButton );
	right.setButton( Qt::RightButton );
	item->mousePressEvent( &right );
	move( 6 );
	QGraphicsSceneMouseEvent release( QEvent::GraphicsSceneMouseRelease );
	release.setButton( Qt::LeftButton );
	item->mouseReleaseEvent( &release );
	CHECK_LAYOUT( "0+20(100) 26+20(100) 50+20(100)", START1 );
}



void TestEditing::roll()
{
	Clips t;
	drag( t.a, 2, 5, Qt::AltModifier );
	CHECK_LAYOUT( "0+25(100) 25+15(105) 50+20(100)", START1 );
	undo();
	CHECK_LAYOUT( START0, START1 );
	// the same cut from its other side
	drag( t.b, 1, -5, Qt::AltModifier );
	CHECK_LAYOUT( "0+15(100) 15+25(95) 50+20(100)", START1 );
	undo();
	// no neighbour, nothing
	int index = get()->undoGroup.activeStack()->index();
	drag( t.c, 2, 5, Qt::AltModifier );
	CHECK_LAYOUT( START0, START1 );
	QCOMPARE( get()->undoGroup.activeStack()->index(), index );
}



void TestEditing::slip()
{
	Clips t;
	// dragged to the right, earlier pictures come in
	drag( t.c, 0, 8, Qt::AltModifier );
	CHECK_LAYOUT( "0+20(100) 20+20(100) 50+20(92)", START1 );
	undo();
	CHECK_LAYOUT( START0, START1 );
	redo();
	CHECK_LAYOUT( "0+20(100) 20+20(100) 50+20(92)", START1 );
	undo();
	drag( t.c, 0, 500, Qt::AltModifier );
	CHECK_LAYOUT( "0+20(100) 20+20(100) 50+20(0)", START1 );
}



void TestEditing::insert()
{
	Clips t;
	Source *added = addSource( "added", 300 );
	added->setInPoint( 2 * SECONDS );
	added->setOutPoint( 8 * SECONDS, 20000 );
	selectSource( added );

	placeAt( 10 );
	get()->placeSource( false, false );
	CHECK_LAYOUT( "0+10(100) 10+6(2) 16+10(110) 26+20(100) 56+20(100)", START1 );
	QCOMPARE( playhead(), 16.0 );
	undo();
	CHECK_LAYOUT( START0, START1 );

	// on all tracks, what starts at the playhead moves too
	get()->placeSource( false, true );
	CHECK_LAYOUT( "0+10(100) 10+6(2) 16+10(110) 26+20(100) 56+20(100)", "16+15(100) 66+20(100)" );
	undo();
	placeAt( 45 );
	get()->placeSource( false, true );
	CHECK_LAYOUT( "0+20(100) 20+20(100) 45+6(2) 56+20(100)", "10+15(100) 66+20(100)" );
}



void TestEditing::overwrite()
{
	Clips t;
	Source *added = addSource( "added", 300 );
	added->setInPoint( 2 * SECONDS );
	added->setOutPoint( 8 * SECONDS, 20000 );
	selectSource( added );

	placeAt( 8 );
	get()->placeSource( true, false );
	CHECK_LAYOUT( "0+8(100) 8+6(2) 14+6(114) 20+20(100) 50+20(100)", START1 );
	undo();
	CHECK_LAYOUT( START0, START1 );

	// over an end, the next clip and a gap
	added->clearInOutPoints();
	added->setOutPoint( 45 * SECONDS, 20000 );
	placeAt( 10 );
	get()->placeSource( true, false );
	CHECK_LAYOUT( "0+10(100) 10+45(0) 55+15(105)", START1 );
	undo();
	CHECK_LAYOUT( START0, START1 );
}



void TestEditing::insertRefusedInATransition()
{
	Clips t;
	overlap( t.b, 0, 18 );
	Source *added = addSource( "added", 6 );
	QString before = layout( 0 );
	int index = get()->undoGroup.activeStack()->index();
	placeAt( 19 );
	QVERIFY( !get()->timeline->placeSource( added, false, false ).isEmpty() );
	placeAt( 13 );  // its end would be at 19
	QVERIFY( !get()->timeline->placeSource( added, true, false ).isEmpty() );
	QCOMPARE( layout( 0 ), before );
	QCOMPARE( get()->undoGroup.activeStack()->index(), index );
}



void TestEditing::playheadComesBackWithUndo()
{
	Clips t;
	Source *added = addSource( "added", 6 );
	selectSource( added );
	for ( int preview = 0; preview < 2; ++preview ) {
		get()->switchButton->setChecked( !preview );
		placeAt( 10.4 );
		double before = playhead();
		get()->placeSource( false, false );
		double after = playhead();
		QVERIFY( qAbs( after - before - 6 ) < 0.1 );
		undo();
		QVERIFY( qAbs( playhead() - before ) < 0.05 );
		redo();
		QVERIFY( qAbs( playhead() - after ) < 0.05 );
		undo();
	}
}



void TestEditing::dragSeveralSources()
{
	Source *first = addSource( "first", 12 );
	Source *second = addSource( "second", 4 );
	second->setInPoint( 1 * SECONDS );
	second->setOutPoint( 3 * SECONDS, 20000 );
	addClip( first, 0, 40, 5 );
	Timeline *timeline = get()->timeline;

	QMimeData mime;
	mime.setData( MIMETYPESOURCE, "0,1 source" );
	auto send = [&]( QEvent::Type type, double seconds ) {
		QGraphicsSceneDragDropEvent event( type );
		event.setMimeData( &mime );
		event.setScenePos( QPointF( seconds * SECONDS / timeline->zoom, timeline->tracks[0]->sceneBoundingRect().center().y() ) );
		if ( type == QEvent::GraphicsSceneDragEnter )
			timeline->dragEnterEvent( &event );
		else if ( type == QEvent::GraphicsSceneDragMove )
			timeline->dragMoveEvent( &event );
		else if ( type == QEvent::GraphicsSceneDrop )
			timeline->dropEvent( &event );
		else
			timeline->dragLeaveEvent( &event );
	};
	send( QEvent::GraphicsSceneDragEnter, 100 );
	QCOMPARE( timeline->droppedGroup.count(), 2 );
	// not over a clip
	double free = timeline->droppedGroup[0].clip->position();
	send( QEvent::GraphicsSceneDragMove, 38 );
	QCOMPARE( timeline->droppedGroup[0].clip->position(), free );
	send( QEvent::GraphicsSceneDragLeave, 0 );
	QVERIFY( timeline->droppedGroup.isEmpty() );
	QVERIFY( viewsAgree() );

	send( QEvent::GraphicsSceneDragEnter, 60 );
	send( QEvent::GraphicsSceneDrop, 60 );
	QCOMPARE( layout( 0 ), QString( "40+5(0) 60+12(0) 72+2(1)" ) );
	QVERIFY( viewsAgree() );
	undo();
	QCOMPARE( layout( 0 ), QString( "40+5(0)" ) );
}



void TestEditing::trackHeight()
{
	Clips t;
	overlap( t.b, 0, 18 );
	Timeline *timeline = get()->timeline;
	auto wheel = [&]( int delta ) {
		QGraphicsSceneWheelEvent event( QEvent::GraphicsSceneWheel );
		event.setDelta( delta );
		event.setModifiers( Qt::ControlModifier | Qt::ShiftModifier );
		timeline->wheelEvent( &event );
	};
	auto allAre = [&]( int height ) {
		bool ok = ::trackHeight() == height;
		for ( int i = 0; i < timeline->tracks.count(); ++i )
			ok = ok && timeline->tracks[i]->rect().height() == height;
		return ok && view( t.a )->rect().height() == height - 3 && view( t.b )->getTransition()->rect().height() == height - 3;
	};
	double zoom = timeline->zoom;
	QVERIFY( allAre( TRACKHEIGHTDEFAULT ) );
	wheel( 120 );
	QVERIFY( allAre( TRACKHEIGHTDEFAULT + 6 ) );
	QCOMPARE( timeline->zoom, zoom );
	for ( int i = 0; i < 30; ++i )
		wheel( 120 );
	QVERIFY( allAre( TRACKHEIGHTMAX ) );
	// the pointer still finds the tracks
	QCOMPARE( timeline->getTrack( QPointF( 0, timeline->tracks[1]->sceneBoundingRect().center().y() ) ), 1 );
	for ( int i = 0; i < 30; ++i )
		wheel( -120 );
	QVERIFY( allAre( TRACKHEIGHTMIN ) );
}
