#include "testwindow.h"

#include <QDragEnterEvent>
#include <QGraphicsSceneDragDropEvent>
#include <QGraphicsView>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneWheelEvent>
#include <QMessageBox>
#include <QStandardPaths>

#include "gui/focusguard.h"
#include "gui/projectclipspage.h"
#include "engine/filtercollection.h"
#include "gui/appdrag.h"
#include "gui/speedcurvedialog.h"
#include <QDoubleSpinBox>
#include <QCheckBox>
#include "gui/mimetypes.h"
#include "timeline/transitionviewitem.h"
#include "timeline/typeitem.h"

#include <thread>
#include <atomic>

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

// QTest leaves the button of a double click pressed for the whole application, which is not what a mouse does
void doubleClick( QWidget *widget, const QPoint &position )
{
	QTest::mouseDClick( widget, Qt::LeftButton, Qt::NoModifier, position );
	QTest::mouseRelease( widget, Qt::LeftButton, Qt::NoModifier, position );
}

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



// a shape resized with the mouse on the picture: undoing it gives its size back, the clip stays
void TestEditing::handleOnThePictureIsUndone()
{
	TopWindow *w = get();
	Source *source = addSource( "handled", 12 );
	Clip *clip = addClip( source, 0, 0, 5 );
	QSharedPointer<GLFilter> shape = FilterCollection::getGlobalInstance()->createVideoFilter( "GLShape" ).staticCast<GLFilter>();
	clip->videoFilters.append( shape );
	Parameter *width = NULL;
	foreach ( Parameter *p, shape->getParameters() ) {
		if ( p->id == "width" )
			width = p;
	}
	QVERIFY( width );
	QUndoStack *stack = w->timeline->undoStack;
	int steps = stack->count();
	double before = width->value.toDouble();

	// taken and released without a change: no step
	w->timeline->ovdDragStarted( shape );
	w->timeline->ovdDragFinished();
	QTest::qWait( 400 );
	QCOMPARE( stack->count(), steps );

	// as the composer does with the moves of the handle
	w->timeline->ovdDragStarted( shape );
	width->value = before + 10;
	w->timeline->ovdDragFinished();
	QTRY_COMPARE( stack->count(), steps + 1 );
	stack->undo();
	QCOMPARE( width->value.toDouble(), before );
	QCOMPARE( layout( 0 ), QString( "0+5(0)" ) );
	stack->redo();
	QCOMPARE( width->value.toDouble(), before + 10 );
	stack->undo();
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



// a move of a clip and of what follows it: the pictures of the clips stay where the clips are
void TestEditing::shiftDragKeepsTheViewsWhereTheClipsAre()
{
	const double moves[] = { 3, 7.3, -3, -5.37, 0.2, 12.77, -9.99 };
	for ( int variant = 0; variant < 3; ++variant ) {
		for ( double seconds : moves ) {
			reset();
			Clips t;
			if ( variant == 1 ) {
				overlap( t.b, 0, 18 );
				overlap( t.c, 0, 36 );
			}
			if ( variant == 2 )
				overlap( t.c, 0, 46 );
			Clip *dragged = variant == 0 ? t.b : t.c;
			drag( dragged, 0, seconds, Qt::ShiftModifier );
			QVERIFY2( viewsAgree(), qPrintable( QString( "variant %1, %2 s" ).arg( variant ).arg( seconds ) ) );
			reset();
			Clips u;
			if ( variant == 1 ) {
				overlap( u.b, 0, 18 );
				overlap( u.c, 0, 36 );
			}
			if ( variant == 2 )
				overlap( u.c, 0, 46 );
			drag( variant == 0 ? u.b : u.c, 0, seconds, Qt::ShiftModifier | Qt::ControlModifier );
			QVERIFY2( viewsAgree(), qPrintable( QString( "all tracks, variant %1, %2 s" ).arg( variant ).arg( seconds ) ) );
		}
	}
}


// the scene can send a move to the clip when the drag is over, with the press of the drag: it moves nothing
void TestEditing::moveAfterTheReleaseMovesNothing()
{
	for ( int variant = 0; variant < 3; ++variant ) {
		reset();
		Clips t;
		Qt::KeyboardModifiers modifiers = variant == 0 ? Qt::NoModifier : variant == 1 ? Qt::ShiftModifier : Qt::ShiftModifier | Qt::ControlModifier;
		ClipViewItem *item = view( t.b );
		QPointF from = item->mapToScene( item->rect().center() );
		drag( t.b, 0, 7, modifiers );
		QVERIFY( viewsAgree() );
		QString layout0 = layout( 0 );
		// as if the mouse went on
		QGraphicsSceneMouseEvent late( QEvent::GraphicsSceneMouseMove );
		late.setButtons( Qt::LeftButton );
		late.setModifiers( modifiers );
		late.setScenePos( from + QPointF( 3 * SECONDS / get()->timeline->zoom, 0 ) );
		item->mouseMoveEvent( &late );
		QCOMPARE( layout( 0 ), layout0 );
		QVERIFY2( viewsAgree(), qPrintable( QString( "variant %1" ).arg( variant ) ) );
	}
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



void TestEditing::moveToAnotherTrackAtTheSameTime()
{
	// used to change the track without a command to undo it
	Clips t;
	// track 1 is free from 25 to 60
	drag( t.c, 0, 0, Qt::ControlModifier, 1 );
	CHECK_LAYOUT( "0+20(100) 20+20(100)", "10+15(100) 50+20(100) 60+20(100)" );
	undo();
	CHECK_LAYOUT( START0, START1 );
	redo();
	CHECK_LAYOUT( "0+20(100) 20+20(100)", "10+15(100) 50+20(100) 60+20(100)" );
	undo();
	CHECK_LAYOUT( START0, START1 );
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



namespace {

// the speed of a clip changes along it, from 1 to 2 (reversed: the other way round for the file)
void speedUp( Clip *clip, bool reversed )
{
	clip->setSpeed( reversed ? -1.0 : 1.0 );
	TimeMap m;
	m.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, 1 ) << TimeMap::Key( clip->length(), 2 ) );
	clip->setTimeMap( m );
}

}

// what an edit takes off a clip which goes at a changing speed comes back with the undo, curve included
void TestEditing::undoGivesTheSpeedCurveBack()
{
	for ( int reversed = 0; reversed < 2; ++reversed ) {
		for ( int how = 0; how < 4; ++how ) {
			reset();
			Clips t;
			speedUp( t.a, reversed );
			speedUp( t.b, reversed );
			ClipState a = t.a->state(), b = t.b->state();
			double lengthA = t.a->length(), lengthB = t.b->length();
			QVERIFY( !a.map.isConstant() );
			QString what = QString( "%1 %2" ).arg( reversed ? "reversed" : "forward" ).arg( how );
			switch ( how ) {
				case 0: drag( t.b, 1, 5 ); break;
				case 1: drag( t.b, 2, -5 ); break;
				case 2: drag( t.b, 1, 5, Qt::ShiftModifier ); break;
				default: drag( t.b, 1, -5, Qt::AltModifier ); break;
			}
			ClipState a2 = t.a->state(), b2 = t.b->state();
			// something was done to the clips
			QVERIFY2( a2 != a || b2 != b || t.a->length() != lengthA || t.b->length() != lengthB, qPrintable( what ) );
			double lengthA2 = t.a->length(), lengthB2 = t.b->length();
			undo();
			QCOMPARE( t.a->length(), lengthA );
			QCOMPARE( t.b->length(), lengthB );
			QVERIFY2( t.a->state() == a, qPrintable( what ) );
			QVERIFY2( t.b->state() == b, qPrintable( what ) );
			redo();
			QCOMPARE( t.a->length(), lengthA2 );
			QCOMPARE( t.b->length(), lengthB2 );
			QVERIFY2( t.a->state() == a2, qPrintable( what ) );
			QVERIFY2( t.b->state() == b2, qPrintable( what ) );
			undo();
			QVERIFY2( t.b->state() == b, qPrintable( what ) );
			// still a curve and not another speed
			QVERIFY2( !t.b->getTimeMap().isConstant(), qPrintable( what ) );
		}
	}
}




// a clip which plays its whole file can have any speed: the length rounded to a picture must not take it out of the file
void TestEditing::aClipOfTheWholeFileTakesAnySpeed()
{
	Timeline *tl = get()->timeline;
	const double frame = SECONDS / 25;
	for ( double fileLength : { 20.0, 20.04, 19.97, 37.3 } ) {
		for ( double speed : { 0.9, 0.75, 0.5, 0.1, 2.0, 1.5 } ) {
			QString what = QString( "file %1 s, speed %2" ).arg( fileLength ).arg( speed );
			Source *source = addSource( "whole", fileLength );
			Clip *clip = addClip( source, 0, 0, fileLength );
			double used = clip->sourceLength();
			// the dialog of a refusal would stop the test
			tl->applyClipSpeed( view( clip ), speed, TimeMap( speed ) );
			QVERIFY2( clip->getSpeed() == speed, qPrintable( what ) );
			// the same part of the file, to a picture, and not more than there is
			QVERIFY2( qAbs( clip->sourceLength() - used ) <= frame * speed, qPrintable( what ) );
			QVERIFY2( clip->start() + clip->sourceLength() <= fileLength * SECONDS + frame / 4, qPrintable( what ) );
			undo();
			get()->sampler->getCurrentScene()->removeClip( clip );
		}
	}
}



// the same part of the file at another speed: the clip gets longer or shorter, and the undo gives all back
void TestEditing::speedCurveChangesTheLengthOfTheClip()
{
	Clips t;
	Timeline *tl = get()->timeline;
	const double frame = SECONDS / 25;
	// on track 1, nothing follows e
	ClipState before = t.e->state();
	double used = t.e->sourceLength();
	QCOMPARE( used, 20 * SECONDS );

	// half the speed: twice the length
	tl->applyClipSpeed( view( t.e ), 0.5, TimeMap( 0.5 ) );
	QCOMPARE( t.e->length(), 40 * SECONDS );
	// the last clip of the timeline is longer: so is the timeline, which the playhead has to be able to follow
	auto timelineCovers = [&]( Clip *clip ) {
		ClipViewItem *v = view( clip );
		return tl->sceneRect().width() >= v->pos().x() + v->rect().width();
	};
	QVERIFY( timelineCovers( t.e ) );
	QVERIFY( t.e->getTimeMap().isConstant() );
	QVERIFY( viewsAgree() );
	undo();
	QCOMPARE( t.e->length(), 20 * SECONDS );
	QVERIFY( t.e->state() == before );
	redo();
	QCOMPARE( t.e->length(), 40 * SECONDS );
	QVERIFY( timelineCovers( t.e ) );
	undo();

	// from normal to twice as fast: the 20 s of the file take 14.6 s, as the speed goes up
	TimeMap ramp;
	ramp.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, 1 ) << TimeMap::Key( 20 * SECONDS, 2 ) );
	tl->applyClipSpeed( view( t.e ), 1.0, ramp );
	QVERIFY( !t.e->getTimeMap().isConstant() );
	QVERIFY( qAbs( t.e->length() - 14.6410 * SECONDS ) <= frame );
	// what it goes through of the file is what it did
	QVERIFY( qAbs( t.e->sourceLength() - 20 * SECONDS ) <= 2 * frame );
	QCOMPARE( t.e->start(), before.start );
	QVERIFY( viewsAgree() );
	ClipState curved = t.e->state();
	double curvedLength = t.e->length();
	undo();
	QVERIFY( t.e->state() == before );
	QCOMPARE( t.e->length(), 20 * SECONDS );
	redo();
	QVERIFY( t.e->state() == curved );
	QCOMPARE( t.e->length(), curvedLength );

	// the same curve again changes nothing
	int steps = get()->undoGroup.activeStack()->index();
	tl->applyClipSpeed( view( t.e ), 1.0, ramp );
	QCOMPARE( get()->undoGroup.activeStack()->index(), steps );

	// reversed: the same curve and the same part of the file, read from its end
	double start = t.e->start();
	tl->applyClipSpeed( view( t.e ), -1.0, ramp );
	QVERIFY( t.e->getSpeed() < 0 );
	QVERIFY( !t.e->getTimeMap().isConstant() );
	QCOMPARE( t.e->start(), start );
	QCOMPARE( t.e->length(), curvedLength );
	undo();
	QVERIFY( t.e->state() == curved );

	// and plain again
	tl->applyClipSpeed( view( t.e ), 2.0, TimeMap( 2.0 ) );
	QVERIFY( t.e->getTimeMap().isConstant() );
	QCOMPARE( t.e->getSpeed(), 2.0 );
	QVERIFY( qAbs( t.e->length() - 10 * SECONDS ) <= frame );
	undo();
	QVERIFY( t.e->state() == curved );
	undo();
	QVERIFY( t.e->state() == before );
	QCOMPARE( t.e->length(), 20 * SECONDS );
}



// the window of the speed: its curve is made with the mouse or with the fields, and says how long the clip becomes
void TestEditing::speedCurveDialogFollowsTheMouse()
{
	// 10 s of the clip, which goes through 20 s of its file: twice as fast
	SpeedCurveDialog dialog( NULL, TimeMap( 2.0 ), 10 * SECONDS, 20 * SECONDS, false );
	dialog.show();
	SpeedGraph *graph = dialog.findChild<SpeedGraph*>();
	QVERIFY( graph );
	QCOMPARE( graph->keyList().count(), 2 );
	QVERIFY( dialog.timeMap().isConstant() );
	QCOMPARE( dialog.newLength(), 10 * SECONDS );

	// a point added on the curve, where nothing is: the speed there is the one of the curve
	QPoint a = graph->keyPosition( 0 ), b = graph->keyPosition( 1 );
	QPoint middle( (a.x() + b.x()) / 2, a.y() );
	doubleClick( graph, middle );
	QCOMPARE( graph->keyList().count(), 3 );
	QCOMPARE( graph->current(), 1 );
	QVERIFY( qAbs( graph->keyList()[1].speed - 2.0 ) < 0.05 );
	QVERIFY( dialog.timeMap().isConstant() );

	// the point pulled up: faster there, so the clip is shorter
	QPoint p = graph->keyPosition( 1 );
	QTest::mousePress( graph, Qt::LeftButton, Qt::NoModifier, p );
	// sent to the widget, the pointer of the desktop stays where it is
	QMouseEvent move( QEvent::MouseMove, QPoint( p.x(), p.y() - 40 ), Qt::NoButton, Qt::LeftButton, Qt::NoModifier );
	QApplication::sendEvent( graph, &move );
	QTest::mouseRelease( graph, Qt::LeftButton, Qt::NoModifier, QPoint( p.x(), p.y() - 40 ) );
	QVERIFY( graph->keyList()[1].speed > 2.5 );
	QVERIFY( !dialog.timeMap().isConstant() );
	QVERIFY( dialog.newLength() < 10 * SECONDS );
	// the time stayed, the first point is where it was
	QVERIFY( qAbs( graph->keyList()[1].time - 5 * SECONDS ) < 0.2 * SECONDS );
	QCOMPARE( graph->keyList()[0].time, 0.0 );

	// the fields move the selected point
	graph->setKey( 1, 4 * SECONDS, 3.0 );
	QCOMPARE( graph->keyList()[1].time, 4 * SECONDS );
	QCOMPARE( graph->keyList()[1].speed, 3.0 );
	// not before the first point, nor beyond the next
	graph->setKey( 1, 50 * SECONDS, 3.0 );
	QVERIFY( graph->keyList()[1].time < graph->keyList()[2].time );
	graph->setKey( 0, 3 * SECONDS, 2.0 );
	QCOMPARE( graph->keyList()[0].time, 0.0 );

	// a point goes with the right button, but never down to less than two
	QTest::mouseClick( graph, Qt::RightButton, Qt::NoModifier, graph->keyPosition( 1 ) );
	QCOMPARE( graph->keyList().count(), 2 );
	QVERIFY( !graph->removeKey( 1 ) );
	QVERIFY( !graph->removeKey( 0 ) );

	// the speed of the whole clip is typed: all the points at that speed, the clip as long as it needs
	QDoubleSpinBox *all = dialog.findChildren<QDoubleSpinBox*>().first();
	QCOMPARE( all->suffix(), QString( "x" ) );
	all->setValue( 3.0 );
	QCOMPARE( graph->keyList().count(), 2 );
	QVERIFY( dialog.timeMap().isConstant() );
	QCOMPARE( dialog.timeMap().constantSpeed(), 3.0 );
	QVERIFY( qAbs( dialog.newLength() - 20 * SECONDS / 3 ) < 1 );
	// the field shows the mean speed of a curve
	graph->setKey( 0, 0, 1.0 );
	QVERIFY( qAbs( all->value() - 20 * SECONDS / dialog.newLength() ) < 0.01 );

	// every point at the same speed is not a curve
	graph->setKey( 0, 0, 4.0 );
	graph->setKey( 1, 0, 4.0 );
	QVERIFY( dialog.timeMap().isConstant() );
	QCOMPARE( dialog.timeMap().constantSpeed(), 4.0 );
	QVERIFY( qAbs( dialog.newLength() - 5 * SECONDS ) < 1 );
	QVERIFY( !dialog.isReversed() );
	QVERIFY( !(QApplication::mouseButtons() & Qt::LeftButton) );

	// the pictures are mixed if asked, whichever way the clip goes
	QVERIFY( !dialog.blends() );
	QCheckBox *mix = nullptr;
	QCheckBox *reverse = nullptr;
	QCheckBox *flow = nullptr;
	for ( QCheckBox *c : dialog.findChildren<QCheckBox*>() ) {
		if ( c->text().contains( "Mix" ) )
			mix = c;
		else if ( c->text().contains( "optical flow" ) )
			flow = c;
		else
			reverse = c;
	}
	QVERIFY( mix && reverse && flow );
	// the optical flow is a way to mix: it is asked after the mix is
	QVERIFY( !flow->isEnabled() );
	QVERIFY( !dialog.flows() );
	flow->setChecked( true );
	QVERIFY( !dialog.flows() );
	flow->setChecked( false );
	QVERIFY( mix->isEnabled() );
	mix->setChecked( true );
	QVERIFY( dialog.blends() );
	reverse->setChecked( true );
	QVERIFY( dialog.isReversed() );
	QVERIFY( mix->isEnabled() );
	QVERIFY( dialog.blends() );
	QVERIFY( flow->isEnabled() );
	QVERIFY( !dialog.flows() );
	flow->setChecked( true );
	QVERIFY( dialog.flows() );
	mix->setChecked( false );
	QVERIFY( !dialog.flows() );
	SpeedCurveDialog asked( NULL, TimeMap( 0.5 ), 10 * SECONDS, 5 * SECONDS, false, true, true );
	QVERIFY( asked.blends() );
	QVERIFY( asked.flows() );
	SpeedCurveDialog mixOnly( NULL, TimeMap( 0.5 ), 10 * SECONDS, 5 * SECONDS, false, true );
	QVERIFY( mixOnly.blends() );
	QVERIFY( !mixOnly.flows() );
}



// A number typed in the fields of a point stays as it is typed until it is validated: the window must not take each digit for the
// answer and write it back, which moves the cursor and the digits typed next end up in the wrong place.
void TestEditing::pointFieldsCanBeTypedIn()
{
	SpeedCurveDialog dialog( NULL, TimeMap( 2.0 ), 10 * SECONDS, 20 * SECONDS, false );
	dialog.show();
	SpeedGraph *graph = dialog.findChild<SpeedGraph*>();
	QVERIFY( graph );
	QPoint a = graph->keyPosition( 0 ), b = graph->keyPosition( 1 );
	doubleClick( graph, QPoint( ( a.x() + b.x() ) / 2, a.y() ) );
	QCOMPARE( graph->keyList().count(), 3 );
	QCOMPARE( graph->current(), 1 );

	QDoubleSpinBox *time = NULL, *speed = NULL;
	for ( QDoubleSpinBox *box : dialog.findChildren<QDoubleSpinBox*>() ) {
		if ( box->suffix() == " s" )
			time = box;
		else if ( box->suffix() == "x" && box->isEnabled() && box->maximum() == SpeedGraph::MAXSPEED && box != dialog.findChildren<QDoubleSpinBox*>().first() )
			speed = box;
	}
	QVERIFY( time && speed );

	const QString point = QLocale().decimalPoint();
	auto typeIn = [&]( QDoubleSpinBox *box, const QString &text ) {
		box->setFocus();
		box->selectAll();
		QString typed;
		for ( const QChar &c : text ) {
			QTest::keyClick( box, c.toLatin1() );
			typed += c;
			// what is in the field is what has been typed so far, then the suffix
			QString shown = box->lineEdit()->text();
			if ( !shown.startsWith( typed ) )
				return QString( "after \"%1\" the field shows \"%2\"" ).arg( typed ).arg( shown );
		}
		return QString();
	};

	QString error = typeIn( time, QString( "3" ) + point + "75" );
	QVERIFY2( error.isEmpty(), qPrintable( error ) );
	QTest::keyClick( time, Qt::Key_Return );
	QVERIFY2( dialog.isVisible(), "Return in a field of the point closed the window" );
	QVERIFY2( qAbs( graph->keyList()[1].time - 3.75 * SECONDS ) < 0.01 * SECONDS, qPrintable( QString::number( graph->keyList()[1].time / SECONDS ) ) );

	error = typeIn( speed, QString( "1" ) + point + "25" );
	QVERIFY2( error.isEmpty(), qPrintable( error ) );
	QTest::keyClick( speed, Qt::Key_Return );
	QVERIFY2( qAbs( graph->keyList()[1].speed - 1.25 ) < 0.01, qPrintable( QString::number( graph->keyList()[1].speed ) ) );

	// the arrows still act at once
	double before = graph->keyList()[1].time;
	QTest::keyClick( time, Qt::Key_Up );
	QVERIFY( graph->keyList()[1].time > before );
}



// the end of a clip goes at the speed which is asked, and the clip gets as long as it needs
void TestEditing::speedCurveEndsWhereTheClipEnds()
{
	// 20 s of the file, as they are
	SpeedCurveDialog dialog( NULL, TimeMap( 1.0 ), 20 * SECONDS, 20 * SECONDS, false );
	dialog.show();
	SpeedGraph *graph = dialog.findChild<SpeedGraph*>();
	QVERIFY( graph );
	// a slow end: the last point down to the lowest speed, which takes the clip beyond its old end
	graph->setKey( 1, 0, 0.01 );
	QCOMPARE( graph->keyList().count(), 2 );
	QCOMPARE( graph->keyList()[1].speed, 0.01 );
	// 20 s of the file at a speed which goes from 1 to 0.01: twice that
	QVERIFY( qAbs( graph->keyList()[1].time - 2 * 20 * SECONDS / 1.01 ) < 0.001 * SECONDS );
	QVERIFY( qAbs( dialog.newLength() - graph->keyList()[1].time ) < 0.001 * SECONDS );
	TimeMap m = dialog.timeMap();
	QVERIFY( !m.isConstant() );
	QVERIFY( qAbs( m.span( 0, dialog.newLength() ) - 20 * SECONDS ) < 0.001 * SECONDS );

	// a point on the way: the end is where the file is used up, and it moves
	QPoint a = graph->keyPosition( 0 ), b = graph->keyPosition( 1 );
	doubleClick( graph, QPoint( (a.x() + b.x()) / 2, a.y() ) );
	QCOMPARE( graph->keyList().count(), 3 );
	double end = dialog.newLength();
	graph->setKey( 1, graph->keyList()[1].time, 1.0 );
	// faster on the way, so the file is used up sooner
	QVERIFY( dialog.newLength() < end );
	QVERIFY( qAbs( dialog.timeMap().span( 0, dialog.newLength() ) - 20 * SECONDS ) < 0.001 * SECONDS );
	// the point cannot be taken beyond the end: it stops where the file is used up
	graph->setKey( 1, 1000 * SECONDS, 1.0 );
	QVERIFY( graph->keyList()[1].time < graph->keyList()[2].time );
	QVERIFY( qAbs( dialog.timeMap().span( 0, dialog.newLength() ) - 20 * SECONDS ) < 0.001 * SECONDS );
	// the first point
	graph->setKey( 0, 0, 0.5 );
	QCOMPARE( graph->keyList()[0].time, 0.0 );
	QVERIFY( qAbs( dialog.timeMap().span( 0, dialog.newLength() ) - 20 * SECONDS ) < 0.001 * SECONDS );
	// the end and the beginning are not taken off
	QVERIFY( !graph->removeKey( 0 ) );
	QVERIFY( !graph->removeKey( graph->keyList().count() - 1 ) );
	QVERIFY( graph->removeKey( 1 ) );
	QCOMPARE( graph->keyList().count(), 2 );
	QVERIFY( qAbs( dialog.timeMap().span( 0, dialog.newLength() ) - 20 * SECONDS ) < 0.001 * SECONDS );

	// a clip which has a curve opens on it, up to its end
	TimeMap ramp;
	ramp.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, 1 ) << TimeMap::Key( 10 * SECONDS, 1 ) << TimeMap::Key( 100 * SECONDS, 0.5 ) );
	double used = ramp.span( 0, 16 * SECONDS );
	SpeedCurveDialog again( NULL, ramp, 16 * SECONDS, used, false );
	SpeedGraph *g = again.findChild<SpeedGraph*>();
	QCOMPARE( g->keyList().count(), 3 );
	QVERIFY( qAbs( g->keyList().last().time - 16 * SECONDS ) < 0.001 * SECONDS );
	QVERIFY( qAbs( again.newLength() - 16 * SECONDS ) < 0.001 * SECONDS );
}



// the window of the speed of a clip: closed, or validated as it is, it leaves the curve of the clip; a speed typed in it is a plain one
void TestEditing::speedWindowKeepsTheCurve()
{
	Clips t;
	Timeline *tl = get()->timeline;
	TimeMap ramp;
	ramp.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, 1 ) << TimeMap::Key( 20 * SECONDS, 2 ) );
	tl->applyClipSpeed( view( t.e ), 1.0, ramp );
	ClipState curved = t.e->state();
	double length = t.e->length();
	QUndoStack *stack = get()->undoGroup.activeStack();
	int steps = stack->index();

	// the window is answered while it is open: closed, as it is, or with a number
	enum { CANCEL, ACCEPT, SET };
	bool found = false;
	auto ask = [&]( int how, double value = 0 ) {
		found = false;
		QTimer::singleShot( 0, [&, how, value]() {
			SpeedCurveDialog *d = qobject_cast<SpeedCurveDialog*>( QApplication::activeModalWidget() );
			if ( !d )
				return;
			found = true;
			if ( how == CANCEL )
				d->reject();
			else {
				if ( how == SET ) {
					// the field of the speed of the whole clip, the first one
					d->findChildren<QDoubleSpinBox*>().first()->setValue( value );
				}
				d->accept();
			}
		} );
		tl->askClipSpeed( view( t.e ) );
		QVERIFY( found );
	};
	ask( CANCEL );
	QVERIFY( t.e->state() == curved );
	QCOMPARE( stack->index(), steps );
	ask( ACCEPT );
	QVERIFY( t.e->state() == curved );
	QCOMPARE( t.e->length(), length );
	QCOMPARE( stack->index(), steps );

	// another speed is another speed
	ask( SET, 2.0 );
	QVERIFY( t.e->getTimeMap().isConstant() );
	QCOMPARE( t.e->getSpeed(), 2.0 );
	QCOMPARE( stack->index(), steps + 1 );
	undo();
	QVERIFY( t.e->state() == curved );
	QCOMPARE( t.e->length(), length );
}



// the option which mixes the pictures of a slow clip is saved with the clip, undone, and goes to the parts of a split
void TestEditing::mixingThePicturesIsPartOfTheEdit()
{
	Clips t;
	Timeline *tl = get()->timeline;
	QUndoStack *stack = get()->undoGroup.activeStack();
	QVERIFY( !t.e->speedBlend() );
	TimeMap half( 0.5 );

	// with a speed
	tl->applyClipSpeed( view( t.e ), 0.5, half, 1 );
	QVERIFY( t.e->speedBlend() );
	QCOMPARE( t.e->length(), 40 * SECONDS );
	undo();
	QVERIFY( !t.e->speedBlend() );
	redo();
	QVERIFY( t.e->speedBlend() );

	// alone: the same speed, the same length
	int steps = stack->index();
	tl->applyClipSpeed( view( t.e ), 0.5, half, 0 );
	QVERIFY( !t.e->speedBlend() );
	QCOMPARE( t.e->length(), 40 * SECONDS );
	QCOMPARE( stack->index(), steps + 1 );
	undo();
	QVERIFY( t.e->speedBlend() );
	// not asked: as it is
	tl->applyClipSpeed( view( t.e ), 0.25, TimeMap( 0.25 ) );
	QVERIFY( t.e->speedBlend() );
	undo();

	// by the optical flow, it is a part of the edit too
	QVERIFY( !t.e->speedFlow() );
	tl->applyClipSpeed( view( t.e ), 0.5, half, 1, 1 );
	QVERIFY( t.e->speedBlend() && t.e->speedFlow() );
	undo();
	QVERIFY( t.e->speedBlend() && !t.e->speedFlow() );
	redo();
	QVERIFY( t.e->speedFlow() );
	// not asked: as it is
	tl->applyClipSpeed( view( t.e ), 0.5, half, 1 );
	QVERIFY( t.e->speedFlow() );

	// a copy, and the two parts of a split, have them
	Scene *scene = get()->sampler->getCurrentScene();
	Clip *copy = scene->duplicateClip( t.e );
	QVERIFY( copy->speedBlend() );
	QVERIFY( copy->speedFlow() );
	delete copy;
	Clip *second = scene->sceneSplitClip( t.e, 1, t.e->position() + 10 * SECONDS );
	QVERIFY( second );
	QVERIFY( second->speedBlend() );
	QVERIFY( second->speedFlow() );
	QVERIFY( t.e->speedBlend() );
	QVERIFY( t.e->speedFlow() );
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



void TestEditing::addTransitionOnACut()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	QUndoStack *stack = get()->undoGroup.activeStack();
	Timeline::Cut cut;
	QVERIFY( timeline->cutAfter( view( t.a ), cut ) );
	QCOMPARE( cut.b, t.b );
	QString problem;
	int index = stack->index();
	// centered on the cut: each clip takes half of it from what its file has beyond, the length of the timeline stays
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "", "", problem ), 1 );
	CHECK_LAYOUT( "0+21(100) 19+21(99) 50+20(100)", START1 );
	QVERIFY( t.b->getTransition() );
	QCOMPARE( t.b->getTransition()->length(), 2 * SECONDS );
	QCOMPARE( stack->index(), index + 1 );
	// the following clips did not move
	QCOMPARE( t.c->position(), 50 * SECONDS );
	undo();
	CHECK_LAYOUT( START0, START1 );
	QVERIFY( !t.b->getTransition() );
	redo();
	CHECK_LAYOUT( "0+21(100) 19+21(99) 50+20(100)", START1 );
	undo();

	// the types, and a transition which is there already only changes them
	QVERIFY( timeline->cutAfter( view( t.a ), cut ) );
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "Push", "Hard cut", problem ), 1 );
	QCOMPARE( t.b->getTransition()->getVideoFilter()->getFilterName(), QString( "Push" ) );
	QCOMPARE( t.b->getTransition()->getAudioFilter()->getFilterName(), QString( "Hard cut" ) );
	// the cut which has become a transition is still one to change: its types and its length, around the same middle
	QVERIFY( timeline->cutAfter( view( t.a ), cut ) );
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 5 * SECONDS, "Cover", "", problem ), 1 );
	QCOMPARE( t.b->getTransition()->getVideoFilter()->getFilterName(), QString( "Cover" ) );
	QVERIFY( qAbs( t.b->getTransition()->length() - 5 * SECONDS ) < 0.05 * SECONDS );
	QVERIFY( qAbs( t.b->position() + t.b->length() - 40 * SECONDS ) < 1 );
	QVERIFY( qAbs( ( t.a->position() + t.a->length() + t.b->position() ) / 2 - 20 * SECONDS ) < 0.05 * SECONDS );
	QVERIFY( viewsAgree() );
	// shorter
	QVERIFY( timeline->cutAfter( view( t.a ), cut ) );
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 1 * SECONDS, "", "", problem ), 1 );
	QVERIFY( qAbs( t.b->getTransition()->length() - 1 * SECONDS ) < 0.05 * SECONDS );
	QVERIFY( qAbs( t.b->position() + t.b->length() - 40 * SECONDS ) < 1 );
	QVERIFY( viewsAgree() );
	// each one is a step
	undo();
	undo();
	QVERIFY( qAbs( t.b->getTransition()->length() - 2 * SECONDS ) < 0.05 * SECONDS );
	undo();
	CHECK_LAYOUT( START0, START1 );
	QVERIFY( !t.b->getTransition() );
}



// what is asked is already so: nothing is changed, counted or left in the history
void TestEditing::addTransitionByOverlap()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	QUndoStack *stack = get()->undoGroup.activeStack();
	Timeline::Cut cut;
	QVERIFY( timeline->cutAfter( view( t.a ), cut ) );
	double lengthA = t.a->length(), lengthB = t.b->length(), startB = t.b->position(), startC = t.c->position();
	QString problem;
	int index = stack->index();
	// not made longer: b and what follows it move earlier by the length of the transition
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "", "", problem, true ), 1 );
	QVERIFY( t.b->getTransition() );
	QCOMPARE( t.b->getTransition()->length(), 2 * SECONDS );
	QCOMPARE( t.a->length(), lengthA );
	QCOMPARE( t.b->length(), lengthB );
	QCOMPARE( t.b->position(), startB - 2 * SECONDS );
	QCOMPARE( t.c->position(), startC - 2 * SECONDS );
	QCOMPARE( stack->index(), index + 1 );
	QVERIFY( viewsAgree() );
	// longer: the followers move earlier again
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 3 * SECONDS, "", "", problem, true ), 1 );
	QCOMPARE( t.b->getTransition()->length(), 3 * SECONDS );
	QCOMPARE( t.b->position(), startB - 3 * SECONDS );
	QCOMPARE( t.c->position(), startC - 3 * SECONDS );
	undo();
	QCOMPARE( t.b->getTransition()->length(), 2 * SECONDS );
	QCOMPARE( t.c->position(), startC - 2 * SECONDS );
	undo();
	QVERIFY( !t.b->getTransition() );
	QCOMPARE( t.b->position(), startB );
	QCOMPARE( t.c->position(), startC );
	QVERIFY( viewsAgree() );
	// too long for the clips: shortened, with a word about it
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 100 * SECONDS, "", "", problem, true ), 1 );
	QVERIFY( !problem.isEmpty() );
	QVERIFY( t.b->getTransition()->length() < lengthA );
}



void TestEditing::addTransitionByOverlapOnAllTracks()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	// a clip of another track, after the cut
	Source *more = addSource( "more", 300 );
	Clip *x = addClip( more, 1, 45, 10, 50 );
	double startX = x->position(), startB = t.b->position(), startC = t.c->position();
	Timeline::Cut cut;
	QVERIFY( timeline->cutAfter( view( t.a ), cut ) );
	QString problem;
	// the track of the cut alone: the other one stays
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "", "", problem, true, false ), 1 );
	QCOMPARE( t.c->position(), startC - 2 * SECONDS );
	QCOMPARE( x->position(), startX );
	undo();
	// all of them
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "", "", problem, true, true ), 1 );
	QCOMPARE( t.b->position(), startB - 2 * SECONDS );
	QCOMPARE( t.c->position(), startC - 2 * SECONDS );
	QCOMPARE( x->position(), startX - 2 * SECONDS );
	QVERIFY( viewsAgree() );
	// one step
	undo();
	QCOMPARE( x->position(), startX );
	QCOMPARE( t.b->position(), startB );
	QVERIFY( !t.b->getTransition() );
	QVERIFY( viewsAgree() );
}



void TestEditing::addTransitionsByOverlapOfASelection()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	Source *more = addSource( "more", 300 );
	Clip *x = addClip( more, 1, 25, 10, 50 );
	Clip *y = addClip( more, 1, 35, 10, 50 );
	Clip *z = addClip( more, 1, 45, 10, 50 );
	placeAt( 0 );
	select( x );
	select( y, true );
	select( z, true );
	QList<Timeline::Cut> cuts = timeline->cutsToJoin();
	// three clips which follow each other: a transition on each of the two cuts, none at the two ends
	QCOMPARE( cuts.count(), 2 );
	QString problem;
	QCOMPARE( timeline->addTransitions( cuts, 2 * SECONDS, "", "", problem, true ), 2 );
	QVERIFY( !x->getTransition() );
	QVERIFY( y->getTransition() && z->getTransition() );
	QCOMPARE( x->position(), 25 * SECONDS );
	QCOMPARE( y->position(), 33 * SECONDS );
	QCOMPARE( z->position(), 41 * SECONDS );
	QVERIFY( viewsAgree() );
	undo();
	QCOMPARE( y->position(), 35 * SECONDS );
	QCOMPARE( z->position(), 45 * SECONDS );
	QVERIFY( !y->getTransition() && !z->getTransition() );
}



void TestEditing::overlapTransitionsOfShortClipsInARow()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	Source *more = addSource( "more", 300 );
	// 3 s each: a transition of 2 s on both cuts of the one in the middle would overlap itself
	Clip *x = addClip( more, 1, 25, 3, 50 );
	Clip *y = addClip( more, 1, 28, 3, 50 );
	Clip *z = addClip( more, 1, 31, 3, 50 );
	Clip *w = addClip( more, 1, 34, 3, 50 );
	placeAt( 0 );
	// in the reverse order of the cuts, as a rubber band may select them
	select( w );
	select( z, true );
	select( y, true );
	select( x, true );
	QList<Timeline::Cut> cuts = timeline->cutsToJoin();
	QCOMPARE( cuts.count(), 3 );
	QString problem;
	QCOMPARE( timeline->addTransitions( cuts, 2 * SECONDS, "", "", problem, true ), 3 );
	QVERIFY( y->getTransition() && z->getTransition() && w->getTransition() );
	QVERIFY( viewsAgree() );
	// the transitions of one clip do not overlap each other
	QVERIFY( y->getTransition()->length() + z->getTransition()->length() <= y->length() );
	QVERIFY( z->getTransition()->length() + w->getTransition()->length() <= z->length() );
	undo();
	QVERIFY( !y->getTransition() && !z->getTransition() && !w->getTransition() );
	QCOMPARE( w->position(), 34 * SECONDS );
}



void TestEditing::transitionsOfClipsSelectedByARectangle()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	Source *more = addSource( "more", 300 );
	Clip *x = addClip( more, 1, 25, 3, 50 );
	addClip( more, 1, 28, 3, 50 );
	addClip( more, 1, 31, 3, 50 );
	addClip( more, 1, 34, 3, 50 );
	placeAt( 65 );
	QRectF track = timeline->tracks[1]->sceneBoundingRect();
	double zoom = timeline->zoom;
	// a rectangle over the four clips
	timeline->trackSelectWindow( QPointF( 24 * SECONDS / zoom, track.top() + 1 ) );
	timeline->trackSelectWindowMove( QPointF( 38 * SECONDS / zoom, track.bottom() - 1 ) );
	timeline->trackSelectWindowRelease( false );
	int clips = 0;
	foreach ( AbstractViewItem *av, timeline->selectedItems ) {
		if ( av->data( DATAITEMTYPE ).toInt() == TYPECLIP )
			++clips;
	}
	// the four, and the clip which is before them on the track and touches the first one
	QCOMPARE( clips, 5 );
	QCOMPARE( timeline->cutsToJoin().count(), 4 );
}



void TestEditing::settingsOfTheSelectedTransitions()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	Source *more = addSource( "more", 300 );
	Clip *x = addClip( more, 1, 25, 10, 50 );
	Clip *y = addClip( more, 1, 35, 10, 50 );
	Clip *z = addClip( more, 1, 45, 10, 50 );
	placeAt( 0 );
	select( x );
	select( y, true );
	select( z, true );
	QString problem;
	QCOMPARE( timeline->addTransitions( timeline->cutsToJoin(), 2 * SECONDS, "Push", "", problem ), 2 );
	QSharedPointer<Filter> fy = y->getTransition()->getVideoFilter(), fz = z->getTransition()->getVideoFilter();
	auto curve = [&]( QSharedPointer<Filter> f ) {
		foreach ( Parameter *p, f->getParameters() ) {
			if ( p->id == "curve" )
				return p;
		}
		return (Parameter*)NULL;
	};
	Parameter *py = curve( fy ), *pz = curve( fz );
	QVERIFY( py && pz );
	QVariant before = py->value, wanted = py->value.toInt() == 1 ? 2 : 1;
	QCOMPARE( pz->value, before );
	QUndoStack *stack = get()->undoGroup.activeStack();
	int index = stack->index();
	// the setting made on the transition of the first clip of the selection goes to the others
	QVariant old = py->value;
	py->value = wanted;
	timeline->paramUndoCommand( fy, py, old, wanted );
	QCOMPARE( pz->value, wanted );
	QCOMPARE( stack->index(), index + 1 );
	// another move of the same slider is the same step
	QVariant third = wanted.toInt() == 1 ? 3 : 1;
	py->value = third;
	timeline->paramUndoCommand( fy, py, wanted, third );
	QCOMPARE( pz->value, third );
	QCOMPARE( stack->index(), index + 1 );
	// the selection is still the three clips
	QCOMPARE( timeline->selectedClips().count(), 3 );
	undo();
	QCOMPARE( py->value, before );
	QCOMPARE( pz->value, before );
	// the type
	timeline->selectionTransitionChanged( y, "Cover", true );
	QCOMPARE( y->getTransition()->getVideoFilter()->getFilterName(), QString( "Cover" ) );
	QCOMPARE( z->getTransition()->getVideoFilter()->getFilterName(), QString( "Cover" ) );
	undo();
	QCOMPARE( z->getTransition()->getVideoFilter()->getFilterName(), QString( "Push" ) );
	QCOMPARE( y->getTransition()->getVideoFilter()->getFilterName(), QString( "Push" ) );
}



void TestEditing::settingsOfTheEffectsOfTheSelectedClips()
{
	Source *source = addSource( "s", 40 );
	Clip *a = addClip( source, 0, 0, 5 );
	Clip *b = addClip( source, 0, 5, 5 );
	Clip *c = addClip( source, 0, 10, 5 );
	Timeline *timeline = get()->timeline;
	// a: saturation, then contrast; b: contrast, saturation; c: saturation only and not selected
	for ( const char *id : { "GLSaturation", "GLContrast" } )
		timeline->addFilter( view( a ), id );
	for ( const char *id : { "GLContrast", "GLSaturation" } )
		timeline->addFilter( view( b ), id );
	timeline->addFilter( view( c ), "GLSaturation" );
	auto find = [&]( Clip *clip, const char *id ) {
		for ( int i = 0; i < clip->videoFilters.count(); ++i ) {
			if ( clip->videoFilters.at( i )->getIdentifier() == id )
				return clip->videoFilters.at( i ).staticCast<Filter>();
		}
		return QSharedPointer<Filter>();
	};
	auto first = []( QSharedPointer<Filter> f ) { return f->getParameters().first(); };
	QSharedPointer<Filter> sa = find( a, "GLSaturation" ), sb = find( b, "GLSaturation" ), sc = find( c, "GLSaturation" );
	QSharedPointer<Filter> ca = find( a, "GLContrast" ), cb = find( b, "GLContrast" );
	QVERIFY( sa && sb && sc && ca && cb );
	select( a );
	select( b, true );
	QCOMPARE( timeline->filtersSharingSettings( sa ).count(), 2 );
	QVERIFY( timeline->filtersSharingSettings( sa ).contains( sb ) );
	// only one selected: alone
	select( c );
	QCOMPARE( timeline->filtersSharingSettings( sc ).count(), 1 );
	select( a );
	select( b, true );
	QUndoStack *stack = get()->undoGroup.activeStack();
	int index = stack->index();
	Parameter *pa = first( sa ), *pb = first( sb ), *pc = first( sc ), *qa = first( ca ), *qb = first( cb );
	QVariant beforeContrast = qb->value, oldValue = pa->value;
	QVariant wanted = pa->value.toDouble() + 0.25;
	pa->value = wanted;
	timeline->paramUndoCommand( sa, pa, oldValue, wanted );
	// the same effect of the other one, not the other effect, nor the clip not selected
	QCOMPARE( pb->value, wanted );
	QCOMPARE( qb->value, beforeContrast );
	QVERIFY( pc->value != wanted );
	QCOMPARE( stack->index(), index + 1 );
	QCOMPARE( timeline->selectedClips().count(), 2 );
	undo();
	QCOMPARE( pa->value, oldValue );
	QCOMPARE( pb->value, oldValue );
	Q_UNUSED( qa );
}



void TestEditing::addTransitionAlreadyAsAskedChangesNothing()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	QUndoStack *stack = get()->undoGroup.activeStack();
	Timeline::Cut cut;
	QString problem;
	QVERIFY( timeline->cutAfter( view( t.a ), cut ) );
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "Push", "Hard cut", problem ), 1 );
	QVERIFY( timeline->cutAfter( view( t.a ), cut ) );
	int index = stack->index();
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "Push", "Hard cut", problem ), 0 );
	QCOMPARE( stack->index(), index );
	QVERIFY( problem.isEmpty() );
}



void TestEditing::addTransitionWithoutMuchMedia()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	QUndoStack *stack = get()->undoGroup.activeStack();
	QString problem;
	Timeline::Cut cut;
	// the second clip begins at the start of its file: the first one gives all
	Source *fresh = addSource( "fresh", 300 );
	Clip *g = addClip( fresh, 1, 25, 10, 0 );
	QVERIFY( timeline->cutAfter( view( t.d ), cut ) );
	QCOMPARE( cut.b, g );
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "", "", problem ), 1 );
	QCOMPARE( layout( 1 ), QString( "10+17(100) 25+10(0) 60+20(100)" ) );
	QCOMPARE( g->getTransition()->length(), 2 * SECONDS );
	undo();
	QCOMPARE( layout( 1 ), QString( "10+15(100) 25+10(0) 60+20(100)" ) );

	// a file used from end to end on both sides: nothing to make it with, and nothing is changed
	Source *full = addSource( "full", 10 );
	Clip *h = addClip( full, 1, 80, 10, 0 );
	Clip *i = addClip( full, 1, 90, 10, 0 );
	QVERIFY( timeline->cutAfter( view( h ), cut ) );
	QCOMPARE( cut.b, i );
	int index = stack->index();
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 2 * SECONDS, "", "", problem ), 0 );
	QVERIFY( !problem.isEmpty() );
	QCOMPARE( stack->index(), index );
	QVERIFY( !i->getTransition() );

	// a short handle gives a shorter transition, said in the message
	Source *little = addSource( "little", 50 );
	Clip *j = addClip( little, 0, 100, 10, 20 );
	Clip *k = addClip( little, 0, 110, 10, 30 );
	// the end of j has 20 s, the start of k 30 s but 0.5 s only are left to k's neighbour: a long transition is limited by the clips
	QVERIFY( timeline->cutAfter( view( j ), cut ) );
	QCOMPARE( timeline->addTransitions( QList<Timeline::Cut>() << cut, 100 * SECONDS, "", "", problem ), 1 );
	QVERIFY( k->getTransition() );
	QVERIFY( k->getTransition()->length() < 100 * SECONDS );
	QVERIFY( viewsAgree() );
}



void TestEditing::addTransitionsOfASelectionOrAtThePlayhead()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	// a clip alone: nothing at the playhead far from the cuts
	placeAt( 5 );
	QVERIFY( timeline->cutsToJoin().isEmpty() );
	// at the playhead
	placeAt( 20 );
	QList<Timeline::Cut> cuts = timeline->cutsToJoin();
	QCOMPARE( cuts.count(), 1 );
	QCOMPARE( cuts[0].a, t.a );
	QCOMPARE( cuts[0].b, t.b );
	// the clips selected, those which follow each other
	Source *more = addSource( "more", 300 );
	Clip *x = addClip( more, 1, 25, 10, 50 );
	Clip *y = addClip( more, 1, 35, 10, 50 );
	placeAt( 0 );
	select( t.d );
	select( x, true );
	select( y, true );
	cuts = timeline->cutsToJoin();
	QCOMPARE( cuts.count(), 2 );
	QString problem;
	QCOMPARE( timeline->addTransitions( cuts, 2 * SECONDS, "", "", problem ), 2 );
	QVERIFY( x->getTransition() && y->getTransition() );
	QVERIFY( viewsAgree() );
	// one step for both
	undo();
	QVERIFY( !x->getTransition() && !y->getTransition() );
	QCOMPARE( layout( 1 ), QString( "10+15(100) 25+10(50) 35+10(50) 60+20(100)" ) );
}



void TestEditing::customEffectWithParametersSurvivesDuplicateAndSplit()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	Scene *scene = get()->sampler->getCurrentScene();
	timeline->addFilter( view( t.a ), "GLCustom" );
	QCOMPARE( t.a->videoFilters.count(), 1 );
	GLCustom *custom = (GLCustom*)t.a->videoFilters.at( 0 ).data();
	const QString shader = "//PARAM:gain:Gain:float:1.0:0.0:2.0:TRUE\n//PARAM:tint:Tint:float:0.5:0.0:1.0:FALSE\nvec4 FUNCNAME( vec2 tc ) { return INPUT( tc ); }\n";
	custom->getParameters().first()->value = shader;
	custom->setCustomParams( shader );
	QCOMPARE( custom->getParameters().count(), 3 );
	foreach ( Parameter *p, custom->getParameters() ) {
		if ( p->id == "gain" )
			p->value = 1.5;
	}
	// a copy has the text of the shader, so its parameters, and their values
	Clip *copy = scene->duplicateClip( t.a );
	QCOMPARE( copy->videoFilters.count(), 1 );
	GLCustom *other = (GLCustom*)copy->videoFilters.at( 0 ).data();
	QCOMPARE( other->shaderText(), shader );
	QCOMPARE( other->getParameters().count(), 3 );
	QCOMPARE( other->getParameters().at( 1 )->id, QString( "gain" ) );
	QCOMPARE( other->getParameters().at( 1 )->value.toDouble(), 1.5 );
	delete copy;
	// and the second part of a split too
	Clip *second = scene->sceneSplitClip( t.a, 0, 10 * SECONDS );
	QVERIFY( second );
	QCOMPARE( second->videoFilters.count(), 1 );
	GLCustom *part = (GLCustom*)second->videoFilters.at( 0 ).data();
	QCOMPARE( part->shaderText(), shader );
	QCOMPARE( part->getParameters().count(), 3 );
}



void TestEditing::aCopyOfATransitionIsNotTheOriginal()
{
	Clips t;
	Scene *scene = get()->sampler->getCurrentScene();
	// a transition on the second clip, of a type which has settings
	overlap( t.b, 0, 18 );
	QVERIFY( t.b->getTransition() );
	get()->timeline->transitionChanged( t.b, "Cover", true );
	QSharedPointer<GLFilter> original = t.b->getTransition()->getVideoFilter();
	QCOMPARE( original->getFilterName(), QString( "Cover" ) );
	Parameter *vertical = NULL;
	foreach ( Parameter *p, original->getParameters() ) {
		if ( p->id == "vertical" )
			vertical = p;
	}
	QVERIFY( vertical );
	vertical->value = 1;
	int keys = 0;
	foreach ( Parameter *p, original->getParameters() )
		keys += p->graph.keys.count();

	Clip *copy = scene->duplicateClip( t.b );
	QVERIFY( copy->getTransition() );
	QSharedPointer<GLFilter> other = copy->getTransition()->getVideoFilter();
	QVERIFY( other != original );
	QCOMPARE( other->getFilterName(), QString( "Cover" ) );
	QCOMPARE( copy->getTransition()->length(), t.b->getTransition()->length() );
	// the same settings, with the same keys, not twice
	int copyKeys = 0;
	foreach ( Parameter *p, other->getParameters() ) {
		copyKeys += p->graph.keys.count();
		if ( p->id == "vertical" )
			QCOMPARE( p->value.toInt(), 1 );
	}
	QCOMPARE( copyKeys, keys );
	// but not tied: a change of one is not one of the other
	foreach ( Parameter *p, other->getParameters() ) {
		if ( p->id == "vertical" )
			p->value = 0;
	}
	QCOMPARE( vertical->value.toInt(), 1 );
	// a copy for the history is the same transition, as it always was
	Transition snapshot( t.b->getTransition() );
	QVERIFY( snapshot.getVideoFilter() == original );
	delete copy;
}



// the profile moves clips, which takes the lock of the scene again: it must not wait for itself
void TestEditing::aNewFrameRateMovesTheClips()
{
	Clips t;
	overlap( t.b, 0, 18 );
	Scene *scene = get()->sampler->getCurrentScene();
	Profile profile = scene->getProfile();
	double frame = MICROSECOND / 30;
	profile.setVideoFrameRate( 30 );
	profile.setVideoFrameDuration( frame );
	QVERIFY( get()->sampler->setProfile( profile ) );
	foreach ( Clip *c, QList<Clip*>() << t.a << t.b << t.c ) {
		double frames = c->position() / frame;
		QVERIFY( qAbs( frames - qRound( frames ) ) < 1e-6 );
	}
	profile.setVideoFrameRate( 25 );
	profile.setVideoFrameDuration( MICROSECOND / 25 );
	get()->sampler->setProfile( profile );
}



// the tracks come and go while another thread reads them under the lock, as the composer does
void TestEditing::tracksComeAndGoUnderTheLockOfTheScene()
{
	Clips t;
	Scene *scene = get()->sampler->getCurrentScene();
	int base = scene->tracks.count();
	std::atomic<bool> done( false );
	std::thread worker( [&]() {
		for ( int i = 0; i < 3000; ++i ) {
			scene->addTrack( base );
			scene->removeTrack( base );
		}
		done = true;
	} );
	int bad = 0;
	while ( !done ) {
		QMutexLocker ml( &scene->mutex );
		int n = scene->tracks.count();
		if ( n < base || n > base + 1 )
			++bad;
		for ( int i = 0; i < n; ++i )
			scene->tracks[i]->clipCount();
	}
	worker.join();
	QCOMPARE( bad, 0 );
	QCOMPARE( scene->tracks.count(), base );
}



// During the animation of the zoom the target is not the scale of what is shown: the time of the playhead is its position at the
// scale which is shown
void TestEditing::splitDuringTheZoomAnimationIsAtThePlayhead()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	select( t.a );
	placeAt( 10 );
	double shown = timeline->currentZoom;
	// the target of a zoom which has just begun
	timeline->zoom = shown * 2;
	timeline->splitCurrentClip();
	timeline->zoom = shown;
	CHECK_LAYOUT( "0+10(100) 10+10(110) 20+20(100) 50+20(100)", START1 );
}



// the sound or the picture of clips and tracks cut and given back, in the history, in the project file
void TestEditing::soundAndPictureCanBeCut()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	Scene *scene = get()->sampler->getCurrentScene();

	timeline->muteClips( QList<Clip*>() << t.a << t.b, false, true );
	QVERIFY( t.a->audioMuted() && t.b->audioMuted() );
	QVERIFY( !t.a->videoMuted() && !t.c->audioMuted() );
	undo();
	QVERIFY( !t.a->audioMuted() && !t.b->audioMuted() );
	redo();
	QVERIFY( t.a->audioMuted() && t.b->audioMuted() );
	// what is cut already is not a step of the history
	int steps = get()->undoGroup.activeStack()->count();
	timeline->muteClips( QList<Clip*>() << t.a << t.b, false, true );
	QCOMPARE( get()->undoGroup.activeStack()->count(), steps );
	// one of the two is changed
	timeline->muteClips( QList<Clip*>() << t.a << t.c, false, true );
	QVERIFY( t.c->audioMuted() );
	undo();
	QVERIFY( t.a->audioMuted() && !t.c->audioMuted() );

	timeline->muteTrack( 1, true, true );
	QVERIFY( scene->tracks[1]->videoMuted() && !scene->tracks[1]->audioMuted() && !scene->tracks[0]->videoMuted() );
	QVERIFY( timeline->clipMuted( t.d, true ) && !timeline->clipMuted( t.d, false ) && !timeline->clipMuted( t.a, true ) );
	undo();
	QVERIFY( !scene->tracks[1]->videoMuted() );

	// the shortcut: the selected clips, all cut or given back; the active track if none is selected
	select( t.c );
	timeline->toggleMute( true );
	QVERIFY( t.c->videoMuted() );
	timeline->toggleMute( true );
	QVERIFY( !t.c->videoMuted() );
	select( t.a );
	select( t.c, true );
	timeline->toggleMute( false );
	QVERIFY( t.a->audioMuted() && t.c->audioMuted() );
	timeline->toggleMute( false );
	QVERIFY( !t.a->audioMuted() && !t.c->audioMuted() );
	timeline->itemSelected( NULL );
	int active = timeline->activeTrack();
	timeline->toggleMute( false );
	QVERIFY( scene->tracks[active]->audioMuted() );
	timeline->toggleMute( false );
	QVERIFY( !scene->tracks[active]->audioMuted() );

	// the buttons of the margin
	TrackMargin *margin = get()->timelineView->margin;
	QVERIFY( margin );
	QTest::mouseClick( margin, Qt::LeftButton, Qt::NoModifier, margin->button( 1, true ).center().toPoint() );
	QVERIFY( scene->tracks[1]->videoMuted() && !scene->tracks[1]->audioMuted() );
	QTest::mouseClick( margin, Qt::LeftButton, Qt::NoModifier, margin->button( 1, false ).center().toPoint() );
	QVERIFY( scene->tracks[1]->audioMuted() );
	undo();
	undo();
	QVERIFY( !scene->tracks[1]->audioMuted() && !scene->tracks[1]->videoMuted() );
}



void TestEditing::cutSoundAndPictureAreSavedAndCopied()
{
	Clips t;
	Timeline *timeline = get()->timeline;
	Scene *scene = get()->sampler->getCurrentScene();
	timeline->muteClips( QList<Clip*>() << t.b, false, true );
	timeline->muteClips( QList<Clip*>() << t.e, true, true );
	timeline->muteTrack( 1, false, true );
	timeline->muteTrack( 0, true, true );

	// copies and splits
	Clip *copy = scene->duplicateClip( t.b );
	QVERIFY( copy->audioMuted() && !copy->videoMuted() );
	delete copy;

	QString file = QDir::currentPath() + "/muted.mct";
	QVERIFY( get()->writeProject( file ) );
	get()->savedState = get()->projectState();
	reset();
	QVERIFY( load( file ) );
	scene = get()->sampler->getCurrentScene();
	QVERIFY( !scene->tracks[0]->audioMuted() && scene->tracks[0]->videoMuted() );
	QVERIFY( scene->tracks[1]->audioMuted() && !scene->tracks[1]->videoMuted() );
	QVERIFY( !scene->tracks[0]->clipAt( 0 )->audioMuted() );
	QVERIFY( scene->tracks[0]->clipAt( 1 )->audioMuted() && !scene->tracks[0]->clipAt( 1 )->videoMuted() );
	QVERIFY( scene->tracks[1]->clipAt( 1 )->videoMuted() && !scene->tracks[1]->clipAt( 1 )->audioMuted() );
	QVERIFY( viewsAgree() );
}



void TestEditing::dropATransitionOnATransition()
{
	Source *source = addSource( "s", 20 );
	addClip( source, 0, 0, 5 );
	Clip *b = addClip( source, 0, 4, 5 );
	Timeline *timeline = get()->timeline;
	QVERIFY( b->getTransition() );
	ClipViewItem *item = view( b );
	QVERIFY( item && item->getTransition() );
	QString before = b->getTransition()->getVideoFilter()->getIdentifier();
	QString wanted = before == "GLPush" ? "GLCover" : "GLPush";

	QMimeData mime;
	mime.setData( MIMETYPETRANSITIONVIDEO, wanted.toLatin1() );
	QPointF over = item->getTransition()->sceneBoundingRect().center();
	auto send = [&]( QEvent::Type type ) {
		QGraphicsSceneDragDropEvent event( type );
		event.setMimeData( &mime );
		event.setProposedAction( Qt::CopyAction );
		event.setScenePos( over );
		if ( type == QEvent::GraphicsSceneDragEnter )
			timeline->dragEnterEvent( &event );
		else if ( type == QEvent::GraphicsSceneDragMove )
			timeline->dragMoveEvent( &event );
		else
			timeline->dropEvent( &event );
		return event.isAccepted();
	};
	// the view refuses the whole drag if the scene refuses its start
	QVERIFY( send( QEvent::GraphicsSceneDragEnter ) );
	QVERIFY( send( QEvent::GraphicsSceneDragMove ) );
	QVERIFY( send( QEvent::GraphicsSceneDrop ) );
	QCOMPARE( b->getTransition()->getVideoFilter()->getIdentifier(), wanted );
	undo();
	QCOMPARE( b->getTransition()->getVideoFilter()->getIdentifier(), before );

	// and through the view, as a real drag does
	QGraphicsView *gv = get()->timelineView;
	QWidget *viewport = gv->viewport();
	QPoint at = gv->mapFromScene( over );
	QVERIFY2( viewport->rect().contains( at ), qPrintable( QString( "%1,%2 in %3x%4" ).arg( at.x() ).arg( at.y() ).arg( viewport->width() ).arg( viewport->height() ) ) );
	QDragEnterEvent real( at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier );
	QApplication::sendEvent( viewport, &real );
	QVERIFY( real.isAccepted() );
	QDragMoveEvent realMove( at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier );
	QApplication::sendEvent( viewport, &realMove );
	QVERIFY( realMove.isAccepted() );
	QDropEvent realDrop( at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier );
	QApplication::sendEvent( viewport, &realDrop );
	QCOMPARE( b->getTransition()->getVideoFilter()->getIdentifier(), wanted );
	undo();
	QCOMPARE( b->getTransition()->getVideoFilter()->getIdentifier(), before );
}



void TestEditing::theViewAcceptsADraggedSource()
{
	Source *first = addSource( "first", 12 );
	addSource( "second", 4 );
	addClip( first, 0, 40, 5 );
	Timeline *timeline = get()->timeline;
	QGraphicsView *gv = get()->timelineView;
	QWidget *viewport = gv->viewport();
	QMimeData mime;
	mime.setData( MIMETYPESOURCE, "1 source" );
	// on the free part of the first track, as the real drag does: through the events of the view
	QPoint at = gv->mapFromScene( QPointF( 60 * SECONDS / timeline->zoom, timeline->tracks[0]->sceneBoundingRect().center().y() ) );
	QDragEnterEvent enter( at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier );
	QApplication::sendEvent( viewport, &enter );
	QVERIFY( enter.isAccepted() );
	QDragMoveEvent move( at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier );
	QApplication::sendEvent( viewport, &move );
	QVERIFY( move.isAccepted() );
	QCOMPARE( move.dropAction(), Qt::CopyAction );
	QDragLeaveEvent leave;
	QApplication::sendEvent( viewport, &leave );
}



void TestEditing::anApplicationDragShowsWhatIsAccepted()
{
	Source *source = addSource( "s", 20 );
	addClip( source, 0, 0, 5 );
	Clip *b = addClip( source, 0, 4, 5 );
	ClipViewItem *item = view( b );
	QVERIFY( item && item->getTransition() );
	QString before = b->getTransition()->getVideoFilter()->getIdentifier();
	QString wanted = before == "GLPush" ? "GLCover" : "GLPush";
	QGraphicsView *gv = get()->timelineView;

	QMimeData *mime = new QMimeData();
	mime->setData( MIMETYPETRANSITIONVIDEO, wanted.toLatin1() );
	AppDrag drag( mime );
	QPoint onIt = gv->viewport()->mapToGlobal( gv->mapFromScene( item->getTransition()->sceneBoundingRect().center() ) );
	QPoint elsewhere = gv->viewport()->mapToGlobal( QPoint( gv->viewport()->width() - 3, 3 ) );
	// not over a transition: the cursor says so
	// the pointer is not on a screen in the tests: the widget under it is told
	drag.moveOver( gv->viewport(), elsewhere );
	QVERIFY( !drag.accepted() );
	QCOMPARE( QApplication::overrideCursor()->shape(), Qt::ForbiddenCursor );
	drag.moveOver( gv->viewport(), onIt );
	QVERIFY( drag.accepted() );
	QCOMPARE( QApplication::overrideCursor()->shape(), Qt::DragCopyCursor );
	// the drop looks under the pointer by itself: after one more move over the target
	QPoint last = onIt;
	QVERIFY( drag.accepted() );
	QCOMPARE( drag.dropOver( gv->viewport(), last ), Qt::CopyAction );
	QCOMPARE( b->getTransition()->getVideoFilter()->getIdentifier(), wanted );
	undo();
}



void TestEditing::anEffectDroppedOnAClipIsFoundUnderThePointer()
{
	Source *source = addSource( "s", 20 );
	Clip *clip = addClip( source, 0, 3, 5 );
	Timeline *timeline = get()->timeline;
	ClipViewItem *item = view( clip );
	QVERIFY( item );
	int before = clip->videoFilters.count();
	QMimeData mime;
	mime.setData( MIMETYPEEFFECT, "GLSaturation" );
	auto send = [&]( QEvent::Type type, QPointF at ) {
		QGraphicsSceneDragDropEvent event( type );
		event.setMimeData( &mime );
		event.setProposedAction( Qt::CopyAction );
		event.setScenePos( at );
		if ( type == QEvent::GraphicsSceneDragEnter )
			timeline->dragEnterEvent( &event );
		else if ( type == QEvent::GraphicsSceneDragMove )
			timeline->dragMoveEvent( &event );
		else
			timeline->dropEvent( &event );
		return event.isAccepted();
	};
	QRectF r = item->sceneBoundingRect();
	// the start of the clip counts, and the empty track after its end does not
	QVERIFY( send( QEvent::GraphicsSceneDragEnter, r.center() ) );
	QVERIFY( send( QEvent::GraphicsSceneDragMove, QPointF( r.left() + 3, r.center().y() ) ) );
	QVERIFY( !send( QEvent::GraphicsSceneDragMove, QPointF( r.right() + 20, r.center().y() ) ) );
	QVERIFY( send( QEvent::GraphicsSceneDrop, QPointF( r.left() + 3, r.center().y() ) ) );
	QCOMPARE( clip->videoFilters.count(), before + 1 );
	undo();
	QCOMPARE( clip->videoFilters.count(), before );
}



// the timeline takes no focus: a click on one of its clips must end the typing in the search field
void TestEditing::clickOnAClipEndsTheTypingInTheSearchField()
{
	Source *source = addSource( "typed", 20 );
	Clip *clip = addClip( source, 0, 3, 5 );
	TopWindow *window = get();
	// the other tests never show the window: put it back as it was, whatever happens
	struct Hide {
		TopWindow *w;
		~Hide() { w->hide(); QApplication::setActiveWindow( NULL ); }
	} hide = { window };
	window->show();
	QApplication::setActiveWindow( window );
	QLineEdit *search = window->sourcePage->searchEdit;
	QGraphicsView *gv = window->timelineView;
	QPoint at = gv->mapFromScene( view( clip )->sceneBoundingRect().center() );

	// two clicks on a clip in a row are a double click, which shows the effects: wait between them
	int pause = qApp->doubleClickInterval() + 100;
	QTest::qWait( pause );

	// nothing moves the focus by itself...
	search->setFocus();
	QVERIFY( search->hasFocus() );
	QTest::mouseClick( gv->viewport(), Qt::LeftButton, Qt::NoModifier, at );
	QCOMPARE( window->stackedWidget->currentIndex(), 0 );
	QVERIFY( search->hasFocus() );

	// ...but the guard of the application does
	FocusGuard guard;
	qApp->installEventFilter( &guard );
	QTest::qWait( pause );
	QVERIFY( search->hasFocus() );
	QTest::mouseClick( gv->viewport(), Qt::LeftButton, Qt::NoModifier, at );
	QCOMPARE( window->stackedWidget->currentIndex(), 0 );
	QVERIFY( !search->hasFocus() );
	QVERIFY( QApplication::focusWidget() != search );
	// the clip is selected all the same
	QVERIFY( get()->timeline->selectedClips().contains( clip ) );
	qApp->removeEventFilter( &guard );
}
