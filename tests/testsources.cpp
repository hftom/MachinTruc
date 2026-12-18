#include <QRegularExpression>
#include "testwindow.h"
#include "gui/monitorswitch.h"
#include "gui/appdrag.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QGraphicsScene>
#include <QGraphicsSceneDragDropEvent>
#include <QGraphicsView>
#include <QLineEdit>
#include <QListWidget>
#include <QSlider>
#include <QToolButton>
#include <QMouseEvent>
#include <QPushButton>

#include "gui/focusguard.h"
#include "gui/profiledialog.h"
#include "gui/projectclipspage.h"
#include "gui/presets.h"
#include "videoout/videowidget.h"

#include <QGraphicsSceneWheelEvent>
#include <QScrollBar>
#include <QTest>

#include "timeline/timelineoverview.h"
#include <QSignalSpy>

#include "testsources.h"
#include "gui/monitorswitch.h"

using namespace TestWindow;



namespace {

QListWidget* sourceList() { return get()->sourcePage->findChild<QListWidget*>( "sourceListWidget" ); }

// as the player does while showing a frame of the preview
void showFrame( Source *source, int frame ) { get()->currentFramePts( frame * source->getProfile().getVideoFrameDuration() ); }

void markFrames( Source *source, int first, int last )
{
	showFrame( source, first );
	get()->inButton->click();
	showFrame( source, last );
	get()->outButton->click();
}

}



void TestSources::cleanup()
{
	if ( available() )
		QCOMPARE( unexpectedWindows().join( ", " ), QString() );
}



void TestSources::init()
{
	if ( !available() )
		QSKIP( "no OpenGL display" );
	reset();
}



void TestSources::inAndOutPoints()
{
	TopWindow *w = get();
	// on the timeline they mark the zone of the timeline
	w->switchButton->setChecked( false );
	QVERIFY( !w->inButton->isEnabled() );
	Source *source = addSource( "marked", 12 );
	selectSource( source );
	QVERIFY( w->inButton->isEnabled() && w->outButton->isEnabled() );
	QString text = sourceList()->item( 0 )->text();

	const double frame = source->getProfile().getVideoFrameDuration();
	markFrames( source, 50, 149 );
	QCOMPARE( source->getTrimLength(), 100 * frame );
	QVERIFY( qAbs( w->seekSlider->markStart - 50 * frame / source->getProfile().getStreamDuration() ) < 1e-6 );
	// the text of the source does not change
	QCOMPARE( sourceList()->item( 0 )->text(), text );

	// only that part goes to the timeline
	double start, length;
	QCOMPARE( w->getDroppedCut( 0, MIMETYPESOURCE, source->getFileName(), start, length ), source );
	QCOMPARE( start, source->getProfile().getStreamStartTime() + 50 * frame );
	QCOMPARE( length, 100 * frame );

	w->switchButton->setChecked( true );
	QVERIFY( w->seekSlider->markStart < 0 );
	w->switchButton->setChecked( false );
	QVERIFY( w->inButton->isEnabled() && w->seekSlider->markStart > 0 );

	// saved in the project
	QString file = QDir::currentPath() + "/marked.mct";
	QVERIFY( w->writeProject( file ) );
	showFrame( source, 20 );
	w->inButton->click();
	QVERIFY( w->isProjectModified() );
	w->savedState = w->projectState();
	reset();
	QVERIFY( w->seekSlider->markStart < 0 );
	QVERIFY( load( file ) );
	Source *back = w->sourcePage->getAllSources( false ).value( 0 );
	QVERIFY( back && !w->isProjectModified() );
	QCOMPARE( back->getInPoint(), 50 * frame );
	QCOMPARE( back->getTrimLength(), 100 * frame );

	selectSource( back );
	sourceList()->item( 0 )->setSelected( true );
	QMetaObject::invokeMethod( w->sourcePage, "clearInOutPoints" );
	QVERIFY( !back->isTrimmed() && w->seekSlider->markStart < 0 && w->isProjectModified() );
}



void TestSources::zoneOfTheTimeline()
{
	TopWindow *w = get();
	Timeline *timeline = w->timeline;
	Source *source = addSource( "zoned", 20 );
	addClip( source, 0, 0, 10 );
	auto playhead = [&]( double seconds ) { timeline->setCursorPos( seconds * SECONDS, false ); };
	const double frame = w->sampler->getCurrentScene()->getProfile().getVideoFrameDuration();
	double start, end;
	QVERIFY( w->inButton->isEnabled() && w->outButton->isEnabled() );
	QVERIFY( !timeline->getZone( start, end ) && timeline->zoneRect().isEmpty() );
	QVERIFY( !w->clearZoneAction->isEnabled() );

	// the start alone goes to the end of the timeline
	playhead( 2 );
	w->inButton->click();
	QVERIFY( timeline->getZone( start, end ) );
	QCOMPARE( start, 2 * SECONDS );
	QCOMPARE( end, 10 * SECONDS );
	QVERIFY( w->clearZoneAction->isEnabled() );

	// the frame at the playhead is the last one of the zone
	playhead( 5 );
	w->outButton->click();
	QVERIFY( timeline->getZone( start, end ) );
	QCOMPARE( start, 2 * SECONDS );
	QCOMPARE( end, 5 * SECONDS + frame );
	QCOMPARE( timeline->zoneRect().left(), start / timeline->zoom );
	QCOMPARE( timeline->zoneRect().right(), end / timeline->zoom );
	QVERIFY( qAbs( w->seekSlider->markStart - 0.2 ) < 1e-6 );
	QVERIFY( qAbs( w->seekSlider->markEnd - end / (10 * SECONDS) ) < 1e-6 );
	// and follows the zoom
	double width = timeline->zoneRect().width();
	timeline->setCurrentZoom( timeline->zoom / 2 );
	QCOMPARE( timeline->zoneRect().width(), width * 2 );
	timeline->setCurrentZoom( timeline->zoom );

	// a start after the end forgets the end
	playhead( 7 );
	w->inButton->click();
	QVERIFY( timeline->getZone( start, end ) );
	QCOMPARE( start, 7 * SECONDS );
	QCOMPARE( end, 10 * SECONDS );

	// the preview of a source has its own points
	selectSource( source );
	QVERIFY( w->seekSlider->markStart < 0 );
	showFrame( source, 50 );
	w->inButton->click();
	QVERIFY( source->isTrimmed() );
	w->switchButton->setChecked( true );
	QVERIFY( timeline->getZone( start, end ) && start == 7 * SECONDS );
	QVERIFY( w->seekSlider->markStart > 0 );

	// saved in the project
	playhead( 8 );
	w->outButton->click();
	QString file = QDir::currentPath() + "/zoned.mct";
	QVERIFY( w->writeProject( file ) );
	w->savedState = w->projectState();
	playhead( 3 );
	w->inButton->click();
	QVERIFY( w->isProjectModified() );
	w->savedState = w->projectState();
	reset();
	QVERIFY( !timeline->getZone( start, end ) && timeline->zoneRect().isEmpty() );
	QVERIFY( load( file ) );
	QVERIFY( !w->isProjectModified() );
	QVERIFY( timeline->getZone( start, end ) && !timeline->zoneRect().isEmpty() );
	QCOMPARE( start, 7 * SECONDS );
	QCOMPARE( end, 8 * SECONDS + frame );

	w->clearZoneAction->trigger();
	QVERIFY( !timeline->getZone( start, end ) && timeline->zoneRect().isEmpty() );
	QVERIFY( !w->clearZoneAction->isEnabled() && w->seekSlider->markStart < 0 );
}



void TestSources::rulerOfTheTimeline()
{
	TopWindow *w = get();
	Timeline *timeline = w->timeline;
	Source *source = addSource( "ruled", 20 );
	addClip( source, 0, 0, 10 );
	RulerViewItem *ruler = timeline->ruler;
	QGraphicsView *view = w->timelineView;

	// a click or a drag moves the playhead
	QSignalSpy seeks( timeline, SIGNAL(seekTo(double)) );
	auto mouse = [&]( QEvent::Type type, double seconds ) {
		QGraphicsSceneMouseEvent event( type );
		event.setButton( Qt::LeftButton );
		event.setButtons( Qt::LeftButton );
		event.setScenePos( QPointF( seconds * SECONDS / timeline->zoom, 5 ) );
		if ( type == QEvent::GraphicsSceneMousePress )
			ruler->mousePressEvent( &event );
		else
			ruler->mouseMoveEvent( &event );
	};
	mouse( QEvent::GraphicsSceneMousePress, 4 );
	mouse( QEvent::GraphicsSceneMouseMove, 6 );
	mouse( QEvent::GraphicsSceneMouseMove, -3 );
	QCOMPARE( seeks.count(), 3 );
	QCOMPARE( seeks[0][0].toDouble(), 4 * SECONDS );
	QCOMPARE( seeks[1][0].toDouble(), 6 * SECONDS );
	QCOMPARE( seeks[2][0].toDouble(), 0.0 );

	// over the clips, and on top of the view when the tracks are scrolled
	QCOMPARE( ruler->rect().width(), timeline->tracks[0]->rect().width() );
	while ( timeline->tracks.count() < 20 )
		timeline->addTrack( timeline->tracks.count(), true );
	QApplication::sendPostedEvents();
	QScrollBar *bar = view->verticalScrollBar();
	QTRY_VERIFY( bar->maximum() > 100 );
	bar->setValue( 100 );
	QVERIFY( ruler->y() > 0 );
	QCOMPARE( ruler->y(), view->mapToScene( 0, 0 ).y() );
	bar->setValue( 0 );
	QCOMPARE( ruler->y(), 0.0 );
	// the last track can be seen entirely
	QVERIFY( timeline->sceneRect().bottom() >= timeline->tracks[0]->sceneBoundingRect().bottom() - 1 );
}



void TestSources::playheadAndActiveTrack()
{
	TopWindow *w = get();
	Timeline *timeline = w->timeline;
	Source *source = addSource( "pointed", 20 );
	addClip( source, 0, 0, 10 );
	addClip( source, 1, 2, 4 );
	timeline->updateAfterEdit( false, true );
	QApplication::sendPostedEvents();
	CursorViewItem *cursor = timeline->cursor;
	QGraphicsView *view = w->timelineView;

	// grabbed on both sides of its position, where the line is
	timeline->setCursorPos( 3 * SECONDS, false );
	const double x = cursor->x();
	QCOMPARE( x, 3 * SECONDS / timeline->zoom );
	QVERIFY( cursor->contains( QPointF( -4, 30 ) ) && cursor->contains( QPointF( 4, 30 ) ) );
	QVERIFY( !cursor->contains( QPointF( -8, 30 ) ) && !cursor->contains( QPointF( 8, 30 ) ) );
	QSignalSpy seeks( timeline, SIGNAL(seekTo(double)) );
	QGraphicsSceneMouseEvent press( QEvent::GraphicsSceneMousePress ), move( QEvent::GraphicsSceneMouseMove );
	press.setButtons( Qt::LeftButton );
	press.setScenePos( QPointF( x - 4, 30 ) );
	cursor->mousePressEvent( &press );
	move.setButtons( Qt::LeftButton );
	move.setScenePos( QPointF( x - 4 + 2 * SECONDS / timeline->zoom, 30 ) );
	cursor->mouseMoveEvent( &move );
	cursor->mouseReleaseEvent( &move );
	// moved by what the mouse has, wherever it was grabbed
	QCOMPARE( seeks.last()[0].toDouble(), 5 * SECONDS );

	// a click in a track, on a clip or not, leaves the active one
	auto middle = [&]( int track ) { return timeline->tracks[track]->sceneBoundingRect().center().y(); };
	QCOMPARE( cursor->getActiveTrack(), 0 );
	for ( double seconds : { 8.0, 3.0 } ) {
		QTest::mouseClick( view->viewport(), Qt::LeftButton, Qt::NoModifier,
			view->mapFromScene( QPointF( seconds * SECONDS / timeline->zoom, middle( 1 ) ) ) );
	}
	QCOMPARE( cursor->getActiveTrack(), 0 );

	// the margin at the left of the tracks chooses it, and hides nothing of them
	TrackMargin *margin = w->timelineView->trackMargin();
	// never shown: the pending resizes are delivered by drawing it
	view->grab();
	QCOMPARE( margin->geometry().right() + 1, view->viewport()->geometry().left() );
	QCOMPARE( margin->height(), view->viewport()->height() );
	auto click = [&]( int track ) {
		QTest::mouseClick( margin, Qt::LeftButton, Qt::NoModifier, QPoint( 5, view->mapFromScene( 0, middle( track ) ).y() ) );
	};
	click( 1 );
	QCOMPARE( cursor->getActiveTrack(), 1 );
	click( 2 );
	QCOMPARE( cursor->getActiveTrack(), 2 );
	// not on the ruler
	QTest::mouseClick( margin, Qt::LeftButton, Qt::NoModifier, QPoint( 5, 5 ) );
	QCOMPARE( cursor->getActiveTrack(), 2 );
	// with the tracks scrolled
	while ( timeline->tracks.count() < 20 )
		timeline->addTrack( timeline->tracks.count(), true );
	QApplication::sendPostedEvents();
	QTRY_VERIFY( view->verticalScrollBar()->maximum() > 100 );
	view->verticalScrollBar()->setValue( view->verticalScrollBar()->maximum() );
	click( 0 );
	QCOMPARE( cursor->getActiveTrack(), 0 );
}



void TestSources::overviewOfTheTimeline()
{
	TopWindow *w = get();
	Timeline *timeline = w->timeline;
	TimelineOverview *overview = w->timelineOverview;
	QGraphicsView *view = w->timelineView;
	QScrollBar *bar = view->horizontalScrollBar();
	Source *source = addSource( "long", 700 );
	addClip( source, 0, 0, 600 );
	timeline->updateAfterEdit( false, true );
	// never shown: the pending resizes are delivered by drawing it
	view->resize( 800, 200 );
	view->grab();
	overview->resize( 800, OVERVIEWHEIGHT );
	timeline->setCursorPos( 5 * SECONDS, false );
	bar->setValue( 0 );

	auto total = [&]() { return timeline->sceneRect().width() * timeline->shownZoom(); };
	auto start = [&]() { return bar->value() * timeline->shownZoom(); };
	auto shown = [&]() { return view->viewport()->width() * timeline->shownZoom(); };
	auto mouse = [&]( QEvent::Type type, double x ) {
		QMouseEvent event( type, QPointF( x, 20 ), Qt::LeftButton, type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier );
		QApplication::sendEvent( overview, &event );
	};
	// no scroll bar anymore
	QCOMPARE( view->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff );
	QCOMPARE( overview->frameRect().left(), 0.0 );
	QVERIFY( qAbs( overview->frameRect().width() - shown() / total() * 800 ) < 1 );

	QSignalSpy seeks( timeline, SIGNAL(seekTo(double)) );
	// a click shows this place, centered
	mouse( QEvent::MouseButtonPress, 400 );
	mouse( QEvent::MouseButtonRelease, 400 );
	QVERIFY( qAbs( start() + shown() / 2 - total() / 2 ) < 2 * timeline->shownZoom() );
	QVERIFY( qAbs( overview->frameRect().center().x() - 400 ) < 1 );

	// the frame dragged
	double before = start();
	mouse( QEvent::MouseButtonPress, 400 );
	QVERIFY( timeline->viewHeld );
	mouse( QEvent::MouseMove, 500 );
	mouse( QEvent::MouseButtonRelease, 500 );
	QVERIFY( !timeline->viewHeld );
	QVERIFY( qAbs( start() - before - total() / 8 ) < 2 * timeline->shownZoom() );

	// its right side dragged: another scale, the start staying
	double zoom = timeline->zoom;
	before = start();
	QRectF frame = overview->frameRect();
	mouse( QEvent::MouseButtonPress, frame.right() );
	mouse( QEvent::MouseMove, frame.right() + 3 * frame.width() );
	mouse( QEvent::MouseButtonRelease, frame.right() + 3 * frame.width() );
	QCOMPARE( timeline->zoom, zoom * 4 );
	QCOMPARE( timeline->shownZoom(), zoom * 4 );
	QVERIFY( qAbs( start() - before ) < 2 * timeline->shownZoom() );
	// and the left one, the end staying
	before = start() + shown();
	frame = overview->frameRect();
	mouse( QEvent::MouseButtonPress, frame.left() );
	mouse( QEvent::MouseMove, frame.left() + frame.width() / 2 );
	mouse( QEvent::MouseButtonRelease, frame.left() + frame.width() / 2 );
	QCOMPARE( timeline->zoom, zoom * 2 );
	QVERIFY( qAbs( start() + shown() - before ) < 2 * timeline->shownZoom() );

	// a narrow frame can still be grabbed
	timeline->setZoomShowing( 1 * SECONDS, view->viewport()->width() );
	QCOMPARE( overview->frameRect().width(), 12.0 );

	// the playhead has not moved
	QCOMPARE( seeks.count(), 0 );
	QCOMPARE( timeline->playheadTime(), 5 * SECONDS );
	timeline->setZoomShowing( zoom * view->viewport()->width(), view->viewport()->width() );
	bar->setValue( 0 );
}



void TestSources::followingThePlayhead()
{
	TopWindow *w = get();
	Timeline *timeline = w->timeline;
	QGraphicsView *view = w->timelineView;
	Source *source = addSource( "followed", 700 );
	addClip( source, 0, 0, 600 );
	// a few pixels more than what the view can show
	view->resize( 800, 200 );
	view->grab();
	while ( timeline->sceneRect().height() <= view->viewport()->height() )
		timeline->addTrack( timeline->tracks.count(), true );
	timeline->updateAfterEdit( false, true );
	QApplication::sendPostedEvents();
	QScrollBar *vertical = view->verticalScrollBar();
	QTRY_VERIFY( vertical->maximum() > 0 );

	// the playback scrolls along the time, never up or down
	for ( int top : { 0, vertical->maximum() } ) {
		vertical->setValue( top );
		view->horizontalScrollBar()->setValue( 0 );
		QSignalSpy scrolls( vertical, SIGNAL(valueChanged(int)) );
		for ( int i = 0; i < 100; ++i )
			timeline->setCursorPos( i * 2 * SECONDS, true );
		QVERIFY( view->horizontalScrollBar()->value() > 0 );
		QCOMPARE( vertical->value(), top );
		for ( int i = 0; i < scrolls.count(); ++i )
			QCOMPARE( scrolls[i][0].toInt(), top );
		timeline->zoomInOut( true );
		QTRY_COMPARE( timeline->shownZoom(), timeline->zoom );
		QCOMPARE( vertical->value(), top );
		timeline->setZoomShowing( timeline->zoom * 2 * view->viewport()->width(), view->viewport()->width() );
	}
}



void TestSources::zoomWithTheWheel()
{
	TopWindow *w = get();
	Timeline *timeline = w->timeline;
	QGraphicsView *view = w->timelineView;
	QScrollBar *bar = view->horizontalScrollBar();
	Source *source = addSource( "wheeled", 700 );
	addClip( source, 0, 0, 600 );
	timeline->updateAfterEdit( false, true );
	view->resize( 800, 200 );
	view->grab();
	timeline->setCursorPos( 5 * SECONDS, false );
	bar->setValue( 4000 );

	auto timeAt = [&]( double x ) { return (bar->value() + x) * timeline->shownZoom(); };
	// the wheel with the pointer at this pixel of the view
	auto wheel = [&]( double x, bool in ) {
		QGraphicsSceneWheelEvent event( QEvent::GraphicsSceneWheel );
		event.setModifiers( Qt::ControlModifier );
		event.setDelta( in ? 120 : -120 );
		event.setScenePos( QPointF( view->mapToScene( 0, 0 ).x() + x, 50 ) );
		timeline->wheelEvent( &event );
		QTRY_COMPARE( timeline->shownZoom(), timeline->zoom );
	};

	// what is under the pointer stays there
	double zoom = timeline->zoom;
	for ( double x : { 100.0, 600.0 } ) {
		double time = timeAt( x );
		wheel( x, true );
		QCOMPARE( timeline->zoom, zoom / 2 );
		QVERIFY( qAbs( timeAt( x ) - time ) <= timeline->shownZoom() );
		wheel( x, false );
		QVERIFY( qAbs( timeAt( x ) - time ) <= 2 * timeline->shownZoom() );
	}
	// the keys keep the playhead in the middle
	timeline->zoomInOut( true );
	QTRY_COMPARE( timeline->shownZoom(), timeline->zoom );
	QVERIFY( qAbs( timeAt( view->viewport()->width() / 2.0 ) - 5 * SECONDS ) < 30 * timeline->shownZoom() || bar->value() == 0 );
	timeline->setZoomShowing( zoom * view->viewport()->width(), view->viewport()->width() );
}



void TestSources::activeTrackStays()
{
	Timeline *timeline = get()->timeline;
	Source *source = addSource( "kept", 20 );
	addClip( source, 2, 0, 5 );
	auto active = [&]() { return timeline->tracks[timeline->cursor->getActiveTrack()]; };
	// as the menu of the tracks asks for them
	auto add = [&]( int index ) { emit timeline->trackRequest( false, index ); };
	auto remove = [&]( int index ) { emit timeline->trackRequest( true, index ); };
	timeline->cursor->setActiveTrack( 1 );
	TrackViewItem *track = active();
	const int count = timeline->tracks.count();
	// added below, then above
	add( 0 );
	QCOMPARE( timeline->tracks.count(), count + 1 );
	QCOMPARE( active(), track );
	add( timeline->tracks.count() );
	QCOMPARE( active(), track );
	// removed below
	remove( 0 );
	QCOMPARE( timeline->tracks.count(), count + 1 );
	QCOMPARE( active(), track );
	// itself removed: the one which was above takes its place
	TrackViewItem *above = timeline->tracks[2];
	remove( 1 );
	QCOMPARE( active(), above );
	get()->undoGroup.activeStack()->undo();
	QCOMPARE( active(), above );
	// the top one removed
	timeline->cursor->setActiveTrack( timeline->tracks.count() - 1 );
	remove( timeline->tracks.count() - 1 );
	QCOMPARE( timeline->cursor->getActiveTrack(), timeline->tracks.count() - 1 );
	// another project starts on the first track
	reset();
	QCOMPARE( timeline->cursor->getActiveTrack(), 0 );
}



void TestSources::dragFromThePlayer()
{
	TopWindow *w = get();
	Source *source = addSource( "played", 12 );
	selectSource( source );
	markFrames( source, 50, 149 );

	VideoWidget *video = w->vw;
	QObject::disconnect( video, SIGNAL(dragRequested()), w, SLOT(dragFromPreview()) );
	int asked = 0;
	QMetaObject::Connection counter = QObject::connect( video, &VideoWidget::dragRequested, [&](){ ++asked; } );
	auto mouse = [&]( QEvent::Type type, int x ) {
		QMouseEvent event( type, QPointF( x, 50 ), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier );
		QApplication::sendEvent( video, &event );
	};
	mouse( QEvent::MouseButtonPress, 100 );
	mouse( QEvent::MouseMove, 102 );
	int small = asked;
	mouse( QEvent::MouseMove, 160 );
	mouse( QEvent::MouseMove, 200 );
	mouse( QEvent::MouseButtonRelease, 200 );
	int dragged = asked;
	// not from the picture of the timeline
	w->switchButton->setChecked( true );
	mouse( QEvent::MouseButtonPress, 100 );
	mouse( QEvent::MouseMove, 200 );
	mouse( QEvent::MouseButtonRelease, 200 );
	QObject::disconnect( counter );
	QObject::connect( video, SIGNAL(dragRequested()), w, SLOT(dragFromPreview()) );
	QCOMPARE( small, 0 );
	QCOMPARE( dragged, 1 );
	QCOMPARE( asked, 1 );

	// what is dragged
	w->switchButton->setChecked( false );
	QScopedPointer<QMimeData> mime( w->sourcePage->activeSourceMimeData() );
	QGraphicsSceneDragDropEvent enter( QEvent::GraphicsSceneDragEnter );
	enter.setMimeData( mime.data() );
	enter.setScenePos( w->timeline->tracks[0]->sceneBoundingRect().topLeft() + QPointF( 20, 5 ) );
	w->timeline->dragEnterEvent( &enter );
	Clip *clip = w->timeline->droppedCut.clip;
	QVERIFY( clip && clip->getSource() == source );
	QCOMPARE( clip->length(), 4 * SECONDS );
	QGraphicsSceneDragDropEvent leave( QEvent::GraphicsSceneDragLeave );
	w->timeline->dragLeaveEvent( &leave );
}



void TestSources::clickTheSourceToSeeItAgain()
{
	TopWindow *w = get();
	Source *source = addSource( "clicked", 12 );
	selectSource( source );
	w->switchButton->setChecked( true );
	sourceList()->itemClicked( sourceList()->item( 0 ) );
	QVERIFY( !w->switchButton->isChecked() );
	QCOMPARE( w->sampler->currentScene, w->sampler->preview );
	sourceList()->itemClicked( sourceList()->item( 0 ) );
	QVERIFY( !w->switchButton->isChecked() );
}



// choosing a pattern or a preset shows it in the player, as a media is
void TestSources::patternsAndPresetsAreShownInThePlayer()
{
	TopWindow *w = get();
	QListWidget *patterns = w->sourcePage->findChild<QListWidget*>( "patternsListWidget" );
	QListWidget *titles = w->sourcePage->findChild<QListWidget*>( "presetsListWidget" );
	auto rowOf = [&]( const QString &name ) {
		for ( int i = 0; i < titles->count(); ++i ) {
			if ( titles->item( i )->text() == name )
				return i;
		}
		return -1;
	};
	const int CREDITS = rowOf( "Rolling credits" ), SUBTITLES = rowOf( "Subtitles" );
	QVERIFY( CREDITS >= 0 && SUBTITLES >= 0 );
	if ( !w->sourcePage->getBlankSource() ) {
		QPixmap pixmap( 40, 30 );
		pixmap.fill( Qt::gray );
		w->sourcePage->addBuiltin( "GLSL_Blank", pixmap );
	}
	QVERIFY( patterns->count() > 0 );
	QCOMPARE( titles->count(), Preset::shipped().count() );
	Source *media = addSource( "media", 12 );
	selectSource( media );
	QVERIFY( !w->demo );

	w->switchButton->setChecked( true );
	patterns->setCurrentRow( -1 );
	patterns->setCurrentRow( 0 );
	QVERIFY( w->demo );
	QVERIFY( !w->switchButton->isChecked() );
	QCOMPARE( w->sampler->currentScene, w->sampler->preview );
	Clip *shown = w->sampler->preview->tracks.at( 0 )->clipAt( 0 );
	QCOMPARE( shown->getSource(), ((SourceListItem*)patterns->item( 0 ))->getSource() );
	QCOMPARE( shown->videoFilters.count(), 0 );
	// a pattern does not begin at its first moment, where many are still empty
	QVERIFY( w->sampler->previewPatternTime() >= 5 * SECONDS );

	titles->setCurrentRow( CREDITS );
	QVERIFY( w->demo );
	shown = w->sampler->preview->tracks.at( 0 )->clipAt( 0 );
	QCOMPARE( shown->getSource(), w->sourcePage->getBlankSource() );
	QCOMPARE( shown->videoFilters.count(), 1 );
	QCOMPARE( shown->videoFilters.at( 0 )->getIdentifier(), QString( "GLCredits" ) );
	QCOMPARE( shown->length(), 20 * SECONDS );
	QCOMPARE( w->sampler->previewPatternTime(), 0.0 );
	QCOMPARE( w->demoLength, 20 * SECONDS );
	// nothing to cut in what is shown
	QVERIFY( !w->inButton->isEnabled() );

	// the media again, and back on the timeline
	selectSource( media );
	QVERIFY( !w->demo );
	// pressing a title shows it, the one already current as the others
	w->switchButton->setChecked( true );
	titles->itemPressed( titles->item( SUBTITLES ) );
	QVERIFY( w->demo );
	QVERIFY( !w->switchButton->isChecked() );
	w->switchButton->setChecked( true );
	QVERIFY( !w->demo );
	titles->itemPressed( titles->item( SUBTITLES ) );
	QVERIFY( w->demo );
	QVERIFY( !w->switchButton->isChecked() );

	// a click starts it once, whether the item is already current or not (the
	// press moves the current item, and the release must not start it again)
	QSignalSpy started( w->sourcePage, SIGNAL(presetPreviewed(int)) );
	titles->setCurrentRow( -1 );
	started.clear();
	QWidget *viewport = titles->viewport();
	QRect where = titles->visualItemRect( titles->item( CREDITS ) );
	QTest::mouseClick( viewport, Qt::LeftButton, Qt::NoModifier, where.center() );
	QCOMPARE( started.count(), 1 );
	QCOMPARE( started.last().at( 0 ).toInt(), (int)CREDITS );
	QTest::mouseClick( viewport, Qt::LeftButton, Qt::NoModifier, where.center() );
	QCOMPARE( started.count(), 2 );
}



void TestSources::outPointAtTheFrameRateOfTheSource()
{
	// the project being at 25 images per second
	Source *source = addSource( "fast", 4, 60 );
	selectSource( source );
	markFrames( source, 60, 119 );
	QCOMPARE( source->getTrimLength(), 1 * SECONDS );
	showFrame( source, 239 );
	get()->outButton->click();
	QCOMPARE( source->getTrimLength(), 3 * SECONDS );
}



void TestSources::properties()
{
	TopWindow *w = get();
	Source *source = addSource( "tagged", 12 );
	const Profile file = source->getDetectedProfile();
	Clip *clip = addClip( source, 0, 0, 5 );
	QString project = QDir::currentPath() + "/tagged.mct";
	QVERIFY( w->writeProject( project ) );
	w->currentProjectFile = project;

	Profile values;
	{
		ProfileDialog dialog( NULL, source );
		QVERIFY( dialog.findChild<QComboBox*>( "spcCombo" )->isEnabled() );
		QCOMPARE( dialog.overrides( values ), 0 );
		dialog.findChild<QCheckBox*>( "fullRangeBox" )->setChecked( !file.getVideoColorFullRange() );
		QCOMPARE( dialog.overrides( values ), (int)Profile::FORCE_RANGE );
		dialog.findChild<QDialogButtonBox*>( "buttonBox" )->button( QDialogButtonBox::Reset )->click();
		QCOMPARE( dialog.overrides( values ), 0 );
		dialog.findChild<QDoubleSpinBox*>( "sarSpin" )->setValue( 1.5 );
		w->sampler->setSourceOverrides( source, dialog.overrides( values ), values );
		w->sourcePropertiesChanged( source );
	}
	QCOMPARE( clip->getProfile().getVideoSAR(), 1.5 );
	QVERIFY( w->isProjectModified() );

	// saved apart from what the file says
	QVERIFY( w->writeProject( project ) );
	QVERIFY( load( project ) );
	Source *back = w->sourcePage->getAllSources( false ).value( 0 );
	QVERIFY( back );
	QCOMPARE( back->getProfile().getVideoSAR(), 1.5 );
	QCOMPARE( back->getDetectedProfile().getVideoSAR(), file.getVideoSAR() );
	QVERIFY( !w->isProjectModified() );
}



void TestSources::unsavedChanges()
{
	TopWindow *w = get();
	QVERIFY( !w->isProjectModified() );
	Source *source = addSource( "kept", 12 );
	QVERIFY( w->isProjectModified() );
	addClip( source, 0, 0, 5 );
	QString file = QDir::currentPath() + "/kept.mct";
	QVERIFY( w->writeProject( file ) );
	w->currentProjectFile = file;
	QVERIFY( !w->isProjectModified() );

	// what the undo stack does not know about
	QSharedPointer<Filter> filter = FilterCollection::getGlobalInstance()->sourceVideoFilters[0].create();
	source->videoFilters.append( filter.staticCast<GLFilter>() );
	QVERIFY( w->isProjectModified() );
	QVERIFY( w->writeProject( file ) );
	Profile profile = w->sampler->getCurrentScene()->getProfile();
	profile.setVideoFrameRate( 50 );
	profile.setVideoFrameDuration( 20000 );
	w->sampler->setProfile( profile );
	w->undoGroup.activeStack()->clear();
	QVERIFY( w->isProjectModified() );
	QVERIFY( w->writeProject( file ) );

	QVERIFY( load( file ) );
	QVERIFY( !w->isProjectModified() );
	// a recovered project is not saved
	QVERIFY( load( file, true ) );
	w->currentProjectFile = file;
	QVERIFY( w->isProjectModified() );

	QFile bad( "bad.mct" );
	QVERIFY( bad.open( QFile::WriteOnly ) );
	bad.write( "nothing" );
	bad.close();
	QVERIFY( !load( "bad.mct" ) );
	// not attached to the previous file any more
	QVERIFY( w->currentProjectFile.isEmpty() && !w->isProjectModified() );
}



void TestSources::titleOnlyProject()
{
	TopWindow *w = get();
	w->sourcePage->addBuiltin( "GLSL_Blank", QPixmap() );
	double start, length;
	int preset;
	Source *blank = w->getDroppedCut( 0, MIMETYPESOURCE, "PRESET", start, length, &preset );
	QVERIFY( blank );
	Scene *scene = w->sampler->getCurrentScene();
	Clip *clip = scene->createClip( blank, 0, start, length );
	w->timeline->addPreset( clip, preset );
	scene->addClip( clip, 0 );
	QVERIFY( w->isProjectModified() );
	QString file = QDir::currentPath() + "/title.mct";
	QVERIFY( w->writeProject( file ) );
	QByteArray state = w->projectState();

	reset();
	QVERIFY( load( file ) );
	QCOMPARE( w->projectState(), state );
	QVERIFY( !w->isProjectModified() );
	w->doBackup();
	QVERIFY( QFile::exists( QDir::homePath() + "/MachinTruc/autorecovery.mct" ) );
}


// the presets are a gallery of their own: seen in the player, dragged on the timeline as a blank clip with their effects
void TestSources::presetsAreInTheListAndMakeClips()
{
	TopWindow *w = get();
	QListWidget *list = w->sourcePage->findChild<QListWidget*>( "presetsListWidget" );
	QVERIFY( list );
	if ( !w->sourcePage->getBlankSource() ) {
		QPixmap pixmap( 40, 30 );
		pixmap.fill( Qt::gray );
		w->sourcePage->addBuiltin( "GLSL_Blank", pixmap );
	}
	QList<Preset> shipped = Preset::shipped();
	QVERIFY( shipped.count() > 3 );
	QCOMPARE( list->count(), shipped.count() );
	int row = -1;
	for ( int i = 0; i < shipped.count(); ++i ) {
		QCOMPARE( list->item( i )->text(), shipped[i].displayName() );
		QVERIFY( !list->item( i )->icon().isNull() );
		if ( shipped[i].name == "Lower third" )
			row = i;
	}
	QVERIFY( row >= 0 );

	// chosen, it is shown in the player with all its effects, as long as it was made for
	Source *media = addSource( "media", 12 );
	selectSource( media );
	QVERIFY( !w->demo );
	list->setCurrentRow( row );
	QVERIFY( w->demo );
	Clip *shown = w->sampler->preview->tracks.at( 0 )->clipAt( 0 );
	QCOMPARE( shown->getSource(), w->sourcePage->getBlankSource() );
	QCOMPARE( shown->videoFilters.count(), 3 );
	QCOMPARE( shown->length(), shipped[row].length * SECONDS );
	QCOMPARE( w->demoLength, shipped[row].length * SECONDS );

	// a picture of the page, to look at
	QString images = qEnvironmentVariable( "PRESETS_IMAGES" );
	if ( !images.isEmpty() ) {
		QTabWidget *tabs = w->sourcePage->findChild<QTabWidget*>( "tabWidget" );
		tabs->setCurrentWidget( list->parentWidget() );
		w->sourcePage->resize( 420, 600 );
		QApplication::processEvents();
		w->sourcePage->grab().save( images + "/page.png" );
	}

	// the category shows some of them
	QComboBox *categories = w->sourcePage->presetCategory;
	categories->setCurrentIndex( categories->findData( (int)Preset::BADGES ) );
	int shownCount = 0;
	for ( int i = 0; i < list->count(); ++i ) {
		bool badge = shipped[i].category == Preset::BADGES;
		QCOMPARE( list->item( i )->isHidden(), !badge );
		shownCount += badge;
	}
	QVERIFY( shownCount > 0 && shownCount < list->count() );
	categories->setCurrentIndex( 0 );
	QVERIFY( !list->item( row )->isHidden() );

	// dropped: a blank clip of that length, with the effects over all of it
	double start, length;
	int preset;
	Source *blank = w->getDroppedCut( row, MIMETYPESOURCE, "PRESET", start, length, &preset );
	QCOMPARE( blank, w->sourcePage->getBlankSource() );
	QCOMPARE( preset, row );
	QCOMPARE( length, shipped[row].length * SECONDS );
	Scene *scene = w->sampler->getCurrentScene();
	Clip *clip = scene->createClip( blank, 8 * SECONDS, start, length );
	w->timeline->addPreset( clip, preset );
	QCOMPARE( clip->videoFilters.count(), 3 );
	for ( int i = 0; i < 3; ++i ) {
		QCOMPARE( clip->videoFilters.at( i )->getPosition(), clip->position() );
		QCOMPARE( clip->videoFilters.at( i )->getLength(), clip->length() );
	}
	QCOMPARE( clip->videoFilters.at( 0 )->getIdentifier(), QString( "GLShape" ) );
	QCOMPARE( clip->videoFilters.at( 2 )->getIdentifier(), QString( "GLOverlayText" ) );
	// not a preset of the list
	QVERIFY( !w->getDroppedCut( 999, MIMETYPESOURCE, "PRESET", start, length, &preset ) );
	QCOMPARE( preset, -1 );

	// the same through the drag of the timeline
	QByteArray data = ( QString::number( row ) + " PRESET" ).toLatin1();
	QMimeData mime;
	mime.setData( MIMETYPESOURCE, data );
	QGraphicsSceneDragDropEvent enter( QEvent::GraphicsSceneDragEnter );
	enter.setMimeData( &mime );
	enter.setScenePos( w->timeline->tracks[0]->sceneBoundingRect().topLeft() + QPointF( 20, 5 ) );
	w->timeline->dragEnterEvent( &enter );
	Clip *dragged = w->timeline->droppedCut.clip;
	QVERIFY( dragged );
	QCOMPARE( dragged->videoFilters.count(), 3 );
	QCOMPARE( dragged->length(), shipped[row].length * SECONDS );
	QGraphicsSceneDragDropEvent leave( QEvent::GraphicsSceneDragLeave );
	w->timeline->dragLeaveEvent( &leave );
}



// "Save as a compound effect" of the menu of a clip: the name and the category are asked, and the preset is in the list
void TestSources::effectsOfAClipAreSavedAsAPreset()
{
	TopWindow *w = get();
	QListWidget *list = w->sourcePage->findChild<QListWidget*>( "presetsListWidget" );
	foreach ( const Preset &p, Preset::mine() )
		Preset::remove( p );
	w->sourcePage->populatePresets();
	int before = list->count();

	Source *source = addSource( "decorated", 12 );
	Clip *clip = addClip( source, 0, 0, 6 );
	// nothing to keep from a clip without effects
	w->saveAsPreset( clip );
	QCOMPARE( list->count(), before );

	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLOverlayText" );
	f->setPosition( clip->position() );
	f->setLength( clip->length() );
	for ( Parameter *p : f->getParameters() ) {
		if ( p->id == "text" )
			p->value = "Saved from a clip";
	}
	clip->videoFilters.append( f.staticCast<GLFilter>() );

	// the dialog is answered from the event loop, as it is modal
	auto answer = [&]( const QString &name, bool accept ) {
		QTimer::singleShot( 0, [name, accept](){
			QDialog *dialog = qobject_cast<QDialog*>( QApplication::activeModalWidget() );
			if ( !dialog )
				return;
			dialog->findChild<QLineEdit*>()->setText( name );
			QComboBox *category = dialog->findChild<QComboBox*>();
			category->setCurrentIndex( category->findData( (int)Preset::BADGES ) );
			if ( accept )
				dialog->accept();
			else
				dialog->reject();
		} );
	};
	answer( "Kept clip", false );
	w->saveAsPreset( clip );
	QCOMPARE( list->count(), before );
	answer( "Kept clip", true );
	w->saveAsPreset( clip );
	QCOMPARE( list->count(), before + 1 );
	QCOMPARE( list->item( before )->text(), QString( "Kept clip" ) );
	Preset saved = w->sourcePage->presetAt( before );
	QVERIFY( saved.user );
	// made on a video: no base, it goes on a clip which is there
	QVERIFY( saved.needsClip() );
	QCOMPARE( saved.category, (int)Preset::BADGES );
	QCOMPARE( saved.length, 6.0 );
	QList< QSharedPointer<GLFilter> > made = saved.createFilters( 0, SECONDS );
	QCOMPARE( made.count(), 1 );
	QCOMPARE( made[0]->getIdentifier(), QString( "GLOverlayText" ) );
	for ( Parameter *p : made[0]->getParameters() ) {
		if ( p->id == "text" )
			QCOMPARE( p->value.toString(), QString( "Saved from a clip" ) );
	}
	// "My presets" shows it alone
	QComboBox *categories = w->sourcePage->presetCategory;
	categories->setCurrentIndex( categories->findData( 100 ) );
	int visible = 0;
	for ( int i = 0; i < list->count(); ++i )
		visible += !list->item( i )->isHidden();
	QCOMPARE( visible, 1 );
	categories->setCurrentIndex( 0 );

	// deleted, it goes
	QVERIFY( Preset::remove( saved ) );
	w->sourcePage->populatePresets();
	QCOMPARE( list->count(), before );
}



// what a compound effect is made on is kept with it, and the files from before are made on a blank clip
void TestSources::compoundEffectsKeepTheirBase()
{
	TopWindow *w = get();
	foreach ( const Preset &p, Preset::mine() )
		Preset::remove( p );
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLSaturation" );
	QList< QSharedPointer<GLFilter> > one = QList< QSharedPointer<GLFilter> >() << f.staticCast<GLFilter>();
	QVERIFY( !Preset::save( "On nothing", Preset::EFFECTS, 4.0, one, false, QString() ).isEmpty() );
	QVERIFY( !Preset::save( "On clouds", Preset::BACKGROUNDS, 4.0, one, false, "GLSL_Clouds" ).isEmpty() );
	QVERIFY( !Preset::save( "On blank", Preset::TITLES, 4.0, one ).isEmpty() );
	// a file of before: no base in it
	QString old = Preset::save( "Before", Preset::TITLES, 4.0, one );
	QFile file( old );
	QVERIFY( file.open( QIODevice::ReadOnly ) );
	QString text = QString::fromUtf8( file.readAll() );
	file.close();
	text.replace( QRegularExpression( " base=\"[^\"]*\"" ), "" );
	QVERIFY( !text.contains( "base=" ) );
	QVERIFY( file.open( QIODevice::WriteOnly | QIODevice::Truncate ) );
	file.write( text.toUtf8() );
	file.close();

	QMap<QString, Preset> byName;
	foreach ( const Preset &p, Preset::mine() )
		byName.insert( p.name, p );
	QVERIFY( byName["On nothing"].needsClip() && byName["On nothing"].base.isEmpty() );
	QCOMPARE( byName["On clouds"].base, QString( "GLSL_Clouds" ) );
	QVERIFY( !byName["On clouds"].needsClip() );
	QCOMPARE( byName["On blank"].base, Preset::blankBase() );
	QCOMPARE( byName["Before"].base, Preset::blankBase() );
	QCOMPARE( byName["Before"].category, (int)Preset::TITLES );
	// the ones of the application are all made on a blank clip
	foreach ( const Preset &p, Preset::shipped() )
		QCOMPARE( p.base, Preset::blankBase() );
	// a thumbnail over a picture is still made, at the size asked
	QImage back( 40, 30, QImage::Format_RGB32 );
	back.fill( Qt::red );
	QCOMPARE( byName["On nothing"].thumbnail( 120, 68, back ).size(), QSize( 120, 68 ) );

	// the list shows the categories
	w->sourcePage->populatePresets();
	QComboBox *categories = w->sourcePage->presetCategory;
	QVERIFY( categories->findData( (int)Preset::BACKGROUNDS ) >= 0 && categories->findData( (int)Preset::EFFECTS ) >= 0 );
	foreach ( const Preset &p, Preset::mine() )
		Preset::remove( p );
	w->sourcePage->populatePresets();
}



// Dropped on a clip, a compound effect adds its effects to it; where there is none it makes a clip of its base, if it has one.
void TestSources::compoundEffectsAreDroppedOnAClip()
{
	TopWindow *w = get();
	foreach ( const Preset &p, Preset::mine() )
		Preset::remove( p );
	if ( !w->sourcePage->getBlankSource() )
		w->sourcePage->addBuiltin( "GLSL_Blank", QPixmap() );
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLSaturation" );
	QVERIFY( !Preset::save( "Grade", Preset::EFFECTS, 4.0, QList< QSharedPointer<GLFilter> >() << f.staticCast<GLFilter>(), false, QString() ).isEmpty() );
	w->sourcePage->populatePresets();
	int grade = -1, title = -1;
	for ( int i = 0; i < w->sourcePage->presets.count(); ++i ) {
		if ( w->sourcePage->presets[i].name == "Grade" )
			grade = i;
		if ( w->sourcePage->presets[i].name == "Lower third" )
			title = i;
	}
	QVERIFY( grade >= 0 && title >= 0 );
	double start, length;
	int preset;
	// it can not make a clip
	QVERIFY( !w->getDroppedCut( grade, MIMETYPESOURCE, "PRESET", start, length, &preset ) );
	QCOMPARE( preset, -1 );
	QVERIFY( w->getDroppedCut( title, MIMETYPESOURCE, "PRESET", start, length, &preset ) );

	Source *source = addSource( "grading target", 20 );
	Clip *clip = addClip( source, 0, 2, 12 );
	Timeline *timeline = w->timeline;
	QVERIFY( timeline->tracks.count() >= 2 );
	QUndoStack *stack = timeline->undoStack;
	stack->clear();
	QPointF onClip = view( clip )->sceneBoundingRect().center();
	QPointF empty = timeline->tracks[1]->sceneBoundingRect().topLeft() + QPointF( 20, 5 );
	QCOMPARE( timeline->tracks[1]->childItems().count() > 0 ? 1 : 0, 0 );

	auto drag = [&]( QEvent::Type type, int row, const QPointF &where ) {
		QMimeData mime;
		mime.setData( MIMETYPESOURCE, ( QString::number( row ) + " PRESET" ).toLatin1() );
		QGraphicsSceneDragDropEvent event( type );
		event.setMimeData( &mime );
		event.setScenePos( where );
		event.ignore();
		if ( type == QEvent::GraphicsSceneDragEnter )
			timeline->dragEnterEvent( &event );
		else if ( type == QEvent::GraphicsSceneDragMove )
			timeline->dragMoveEvent( &event );
		else if ( type == QEvent::GraphicsSceneDrop )
			timeline->dropEvent( &event );
		else
			timeline->dragLeaveEvent( &event );
		return event.isAccepted();
	};

	// without a base: over a clip only
	QVERIFY( drag( QEvent::GraphicsSceneDragEnter, grade, onClip ) );
	QVERIFY( !timeline->droppedCut.clip );
	QVERIFY( drag( QEvent::GraphicsSceneDragMove, grade, onClip ) );
	QVERIFY( !drag( QEvent::GraphicsSceneDragMove, grade, empty ) );
	QVERIFY( !timeline->droppedCut.clip );
	QVERIFY( !drag( QEvent::GraphicsSceneDrop, grade, empty ) );
	QCOMPARE( w->sampler->getCurrentScene()->tracks[1]->clipCount(), 0 );
	QCOMPARE( clip->videoFilters.count(), 0 );
	QVERIFY( drag( QEvent::GraphicsSceneDrop, grade, onClip ) );
	QCOMPARE( clip->videoFilters.count(), 1 );
	// over all the clip
	QCOMPARE( clip->videoFilters.at( 0 )->getPosition(), clip->position() );
	QCOMPARE( clip->videoFilters.at( 0 )->getLength(), clip->length() );
	QCOMPARE( clip->videoFilters.at( 0 )->getPositionOffset(), 0.0 );
	QCOMPARE( stack->count(), 1 );
	stack->undo();
	QCOMPARE( clip->videoFilters.count(), 0 );
	stack->redo();
	QCOMPARE( clip->videoFilters.count(), 1 );
	stack->undo();
	stack->clear();

	// with a base: the same on a clip, and a clip where there is none
	QVERIFY( drag( QEvent::GraphicsSceneDragEnter, title, onClip ) );
	QVERIFY( !timeline->droppedCut.clip );
	QVERIFY( drag( QEvent::GraphicsSceneDragMove, title, empty ) );
	QVERIFY( timeline->droppedCut.clip );
	QCOMPARE( timeline->droppedCut.clip->videoFilters.count(), 3 );
	// back over the clip, the one which was being made is gone
	QVERIFY( drag( QEvent::GraphicsSceneDragMove, title, onClip ) );
	QVERIFY( !timeline->droppedCut.clip );
	QVERIFY( drag( QEvent::GraphicsSceneDrop, title, onClip ) );
	QVERIFY( !timeline->droppedCut.clip );
	QCOMPARE( clip->videoFilters.count(), 3 );
	// over all the clip, whatever the length it was made for
	QVERIFY( w->sourcePage->presetAt( title ).length * SECONDS < clip->length() );
	for ( int i = 0; i < 3; ++i ) {
		QCOMPARE( clip->videoFilters.at( i )->getPosition(), clip->position() );
		QCOMPARE( clip->videoFilters.at( i )->getPositionOffset(), 0.0 );
		QCOMPARE( clip->videoFilters.at( i )->getLength(), clip->length() );
	}
	QCOMPARE( stack->count(), 1 );
	stack->undo();
	QCOMPARE( clip->videoFilters.count(), 0 );
	stack->clear();

	// the fades keep their length, at the start and at the end of the clip, as when they are put on it alone
	QSharedPointer<Filter> in = FilterCollection::getGlobalInstance()->createVideoFilter( "GLFadeIn" ),
		out = FilterCollection::getGlobalInstance()->createVideoFilter( "GLFadeOut" );
	in->setLength( 1.5 * SECONDS );
	out->setLength( 2.5 * SECONDS );
	QVERIFY( !Preset::save( "Fades", Preset::EFFECTS, 4.0, QList< QSharedPointer<GLFilter> >() << in.staticCast<GLFilter>()
		<< f.staticCast<GLFilter>() << out.staticCast<GLFilter>(), false, QString() ).isEmpty() );
	w->sourcePage->populatePresets();
	// the rows have moved
	int fades = -1;
	for ( int i = 0; i < w->sourcePage->presets.count(); ++i ) {
		if ( w->sourcePage->presets[i].name == "Fades" )
			fades = i;
		if ( w->sourcePage->presets[i].name == "Grade" )
			grade = i;
		if ( w->sourcePage->presets[i].name == "Lower third" )
			title = i;
	}
	QVERIFY( fades >= 0 );
	stack->clear();
	QVERIFY( drag( QEvent::GraphicsSceneDrop, fades, onClip ) );
	QCOMPARE( clip->videoFilters.count(), 3 );
	QCOMPARE( clip->videoFilters.at( 0 )->getPositionOffset(), 0.0 );
	QCOMPARE( clip->videoFilters.at( 0 )->getLength(), 1.5 * SECONDS );
	QCOMPARE( clip->videoFilters.at( 1 )->getLength(), clip->length() );
	QCOMPARE( clip->videoFilters.at( 2 )->getLength(), 2.5 * SECONDS );
	QCOMPARE( clip->videoFilters.at( 2 )->getPositionOffset(), clip->length() - 2.5 * SECONDS );
	stack->undo();
	QCOMPARE( clip->videoFilters.count(), 0 );
	stack->clear();

	// an effect which was on a part of the clip it was saved from is on the same part of this one
	QSharedPointer<Filter> part = FilterCollection::getGlobalInstance()->createVideoFilter( "GLSaturation" ),
		whole = FilterCollection::getGlobalInstance()->createVideoFilter( "GLSaturation" );
	part->setPositionOffset( 2.5 * SECONDS );
	part->setLength( 5 * SECONDS );
	whole->setLength( 10 * SECONDS );
	QVERIFY( !Preset::save( "Parts", Preset::EFFECTS, 10.0, QList< QSharedPointer<GLFilter> >() << part.staticCast<GLFilter>()
		<< whole.staticCast<GLFilter>(), false, QString() ).isEmpty() );
	w->sourcePage->populatePresets();
	int parts = -1;
	for ( int i = 0; i < w->sourcePage->presets.count(); ++i ) {
		if ( w->sourcePage->presets[i].name == "Parts" )
			parts = i;
		if ( w->sourcePage->presets[i].name == "Grade" )
			grade = i;
		if ( w->sourcePage->presets[i].name == "Lower third" )
			title = i;
	}
	QVERIFY( parts >= 0 );
	stack->clear();
	QVERIFY( drag( QEvent::GraphicsSceneDrop, parts, onClip ) );
	QCOMPARE( clip->videoFilters.count(), 2 );
	// the clip is 12 s: from a quarter to three quarters of it
	QCOMPARE( clip->videoFilters.at( 0 )->getPositionOffset(), 3.0 * SECONDS );
	QCOMPARE( clip->videoFilters.at( 0 )->getLength(), 6.0 * SECONDS );
	QCOMPARE( clip->videoFilters.at( 1 )->getPositionOffset(), 0.0 );
	QCOMPARE( clip->videoFilters.at( 1 )->getLength(), clip->length() );
	// and on a clip of its own length, as it was
	QList< QSharedPointer<GLFilter> > same = w->sourcePage->presetAt( parts ).createFilters( 0, 10 * SECONDS, true );
	QCOMPARE( same.at( 0 )->getPositionOffset(), 2.5 * SECONDS );
	QCOMPARE( same.at( 0 )->getLength(), 5.0 * SECONDS );
	// the picture of the list shows them all
	QCOMPARE( w->sourcePage->presetAt( parts ).createFilters( 0, 10 * SECONDS ).at( 0 )->getLength(), 10.0 * SECONDS );
	stack->undo();
	QCOMPARE( clip->videoFilters.count(), 0 );
	stack->clear();

	// chosen in the list, the effects of a video are shown on the picture of the demonstrations, a title on the blank clip
	QListWidget *list = w->sourcePage->findChild<QListWidget*>( "presetsListWidget" );
	selectSource( source );
	QVERIFY( !w->demo );
	list->setCurrentRow( grade );
	QVERIFY( w->demo );
	Clip *shown = w->sampler->preview->tracks.at( 0 )->clipAt( 0 );
	QVERIFY( shown->getSource() == w->demoSource );
	QCOMPARE( shown->videoFilters.count(), 1 );
	QCOMPARE( shown->length(), 4.0 * SECONDS );
	list->setCurrentRow( title );
	shown = w->sampler->preview->tracks.at( 0 )->clipAt( 0 );
	QCOMPARE( shown->getSource(), w->sourcePage->getBlankSource() );

	// leaving the timeline with nothing made
	QVERIFY( drag( QEvent::GraphicsSceneDragEnter, title, empty ) );
	QVERIFY( timeline->droppedCut.clip );
	drag( QEvent::GraphicsSceneDragLeave, title, empty );
	QVERIFY( !timeline->droppedCut.clip );

	foreach ( const Preset &p, Preset::mine() )
		Preset::remove( p );
	w->sourcePage->populatePresets();
}



// the last entry of the File menu, with the usual key; closing the window is what asks to save
void TestSources::fileMenuHasQuit()
{
	TopWindow *w = get();
	QVERIFY( w->menuFile->actions().last() == w->actionQuit );
	QCOMPARE( w->actionQuit->shortcut(), QKeySequence( QKeySequence::Quit ) );
	QVERIFY( w->actionQuit->isEnabled() );
	QCOMPARE( w->actionQuit->text(), QString( "&Quit" ) );
	QVERIFY( w->actionQuit->receivers( SIGNAL(triggered(bool)) ) > 0 );
}



// off by default, and remembered
void TestSources::reopenOptionIsRemembered()
{
	TopWindow *w = get();
	QVERIFY( w->reopenAction->isCheckable() );
	QVERIFY( !w->reopenAction->isChecked() );
	QVERIFY( w->menuFile->actions().contains( w->reopenAction ) );
	w->reopenAction->setChecked( true );
	QVERIFY( w->appConfig.value( "reopenLastProject" ).toBool() );
	w->reopenAction->setChecked( false );
	QVERIFY( !w->appConfig.value( "reopenLastProject" ).toBool() );
}



void TestSources::recentProjects()
{
	TopWindow *w = get();
	w->appConfig.remove( "recentProjects" );
	// the menu is filled and its actions triggered, without opening it
	auto entries = [&]() {
		w->fillRecentMenu();
		QStringList list;
		foreach ( QAction *action, w->recentMenu->actions() ) {
			// "&1  name  (folder)", but for the last one
			QString name = action->text().section( "  ", 1, 1 );
			if ( !action->isSeparator() )
				list << (name.isEmpty() ? action->text() : name);
		}
		return list.join( "," );
	};
	QCOMPARE( entries(), QString() );
	QVERIFY( !w->recentMenu->isEnabled() );

	Source *source = addSource( "recent", 12 );
	addClip( source, 0, 0, 5 );
	for ( const char *name : { "first", "second & co", "third" } )
		QVERIFY( w->writeProject( QDir::currentPath() + "/" + name + ".mct" ) );
	QCOMPARE( entries(), QString( "third,second && co,first,Clear the list" ) );
	// saved again, it goes first
	QVERIFY( w->writeProject( QDir::currentPath() + "/first.mct" ) );
	QCOMPARE( entries(), QString( "first,third,second && co,Clear the list" ) );

	// a missing one is not shown, and comes back with its file
	QVERIFY( QFile::rename( "third.mct", "away.mct" ) );
	QCOMPARE( entries(), QString( "first,second && co,Clear the list" ) );
	QVERIFY( QFile::rename( "away.mct", "third.mct" ) );

	// opening one
	reset();
	entries();
	w->recentMenu->actions()[1]->trigger();
	QApplication::sendPostedEvents();
	QVERIFY( w->projectLoader );
	QStringList files;
	foreach ( Source *s, w->projectLoader->sourcesList )
		files << s->getFileName();
	foreach ( const QString &file, files ) {
		ThumbRequest request( file, 0 );
		request.thumb = QImage( 40, 30, QImage::Format_RGB32 );
		w->thumbResultReady( request );
	}
	QCOMPARE( w->currentProjectFile, QDir::currentPath() + "/third.mct" );
	QCOMPARE( layout( 0 ), QString( "0+5(0)" ) );
	QCOMPARE( entries(), QString( "third,first,second && co,Clear the list" ) );

	// ten at most
	for ( int i = 0; i < 12; ++i )
		QVERIFY( w->writeProject( QString( "%1/n%2.mct" ).arg( QDir::currentPath() ).arg( i ) ) );
	QCOMPARE( entries().split( "," ).count(), 11 );

	w->recentMenu->actions().last()->trigger();
	QCOMPARE( entries(), QString() );
}




void TestSources::searchAndSortTheMedias()
{
	TopWindow *w = get();
	ProjectSourcesPage *page = w->sourcePage;
	addSource( "IMG_10", 5 );
	addSource( "IMG_2", 30 );
	addSource( "holiday", 10 );
	auto names = [&]( bool onlyShown ) {
		QStringList list;
		for ( int i = 0; i < sourceList()->count(); ++i ) {
			if ( !onlyShown || !sourceList()->item( i )->isHidden() )
				list << ((SourceListItem*)sourceList()->item( i ))->getName();
		}
		return list.join( "," );
	};
	// by name, the numbers being compared as numbers
	QCOMPARE( names( false ), QString( "holiday.mp4,IMG_2.mp4,IMG_10.mp4" ) );
	// by duration, the longest first
	page->sortCombo->setCurrentIndex( page->sortCombo->findData( SourceListItem::BYDURATION ) );
	QCOMPARE( names( false ), QString( "IMG_10.mp4,holiday.mp4,IMG_2.mp4" ) );
	page->orderButton->setChecked( true );
	QCOMPARE( names( false ), QString( "IMG_2.mp4,holiday.mp4,IMG_10.mp4" ) );
	page->orderButton->setChecked( false );
	page->sortCombo->setCurrentIndex( 0 );
	// the search hides the others, and unselects them
	sourceList()->item( 0 )->setSelected( true );
	page->searchEdit->setText( "img" );
	QCOMPARE( names( true ), QString( "IMG_2.mp4,IMG_10.mp4" ) );
	QVERIFY( page->getSelectedSources().isEmpty() );
	// the words are all searched
	page->searchEdit->setText( "img 10" );
	QCOMPARE( names( true ), QString( "IMG_10.mp4" ) );
	// a source added while searching follows the search
	addSource( "IMG_3", 8 );
	QCOMPARE( names( true ), QString( "IMG_10.mp4" ) );
	QCOMPARE( names( false ), QString( "holiday.mp4,IMG_2.mp4,IMG_3.mp4,IMG_10.mp4" ) );
	page->searchEdit->setText( "" );
	// a kind
	page->kindCombo->setCurrentIndex( page->kindCombo->findData( SourceListItem::PICTURES ) );
	QCOMPARE( names( true ), QString() );
	page->kindCombo->setCurrentIndex( page->kindCombo->findData( SourceListItem::VIDEOS ) );
	QCOMPARE( sourceList()->count(), 4 );
	QCOMPARE( names( true ), names( false ) );
	page->kindCombo->setCurrentIndex( 0 );
	// the thumbnails or the list
	page->gridButton->setChecked( false );
	QCOMPARE( sourceList()->viewMode(), QListView::ListMode );
	page->gridButton->setChecked( true );
	QCOMPARE( sourceList()->viewMode(), QListView::IconMode );
}


// Almost nothing takes the focus: a click on the lists, the timeline, the player or a button
// must not leave the cursor in the search field, which keeps the keys from the shortcuts.
void TestSources::clickOutsideTheSearchFieldEndsTheTyping()
{
	FocusGuard guard;
	qApp->installEventFilter( &guard );

	QWidget window;
	window.setAttribute( Qt::WA_DontShowOnScreen );
	QLineEdit *edit = new QLineEdit( &window );
	edit->setClearButtonEnabled( true );
	edit->setText( "img" );
	QLineEdit *other = new QLineEdit( &window );
	other->move( 0, 30 );
	SourceListWidget *list = new SourceListWidget( &window );
	list->setFocusPolicy( Qt::NoFocus );
	list->move( 0, 60 );
	QGraphicsScene scene;
	QGraphicsView *view = new QGraphicsView( &scene, &window );
	view->setFocusPolicy( Qt::NoFocus );
	view->move( 0, 270 );
	QToolButton *button = new QToolButton( &window );
	button->setFocusPolicy( Qt::NoFocus );
	button->move( 250, 0 );
	window.resize( 400, 450 );
	window.show();
	QApplication::setActiveWindow( &window );

	auto typing = [&]() { edit->setFocus(); QVERIFY( edit->hasFocus() ); };
	// the lists, the timeline (a graphics view), a button
	typing();
	QTest::mouseClick( list->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint( 20, 20 ) );
	QVERIFY( !edit->hasFocus() );
	typing();
	QTest::mouseClick( view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint( 20, 20 ) );
	QVERIFY( !edit->hasFocus() );
	typing();
	QTest::mouseClick( button, Qt::LeftButton );
	QVERIFY( !edit->hasFocus() );
	// the right button too
	typing();
	QTest::mouseClick( view->viewport(), Qt::RightButton, Qt::NoModifier, QPoint( 20, 20 ) );
	QVERIFY( !edit->hasFocus() );

	// the field itself, and its button which clears it, go on
	typing();
	QTest::mouseClick( edit, Qt::LeftButton, Qt::NoModifier, QPoint( 10, 10 ) );
	QVERIFY( edit->hasFocus() );
	QToolButton *clear = edit->findChild<QToolButton*>();
	if ( !clear ) {
		foreach ( QWidget *child, edit->findChildren<QWidget*>() ) {
			if ( QString( child->metaObject()->className() ).contains( "Button" ) )
				clear = qobject_cast<QToolButton*>( child );
		}
	}
	// another field takes the focus by itself
	QTest::mouseClick( other, Qt::LeftButton, Qt::NoModifier, QPoint( 10, 10 ) );
	QVERIFY( other->hasFocus() );
	QVERIFY( !edit->hasFocus() );

	// a click in another window leaves the field of this one alone
	typing();
	QWidget elsewhere;
	elsewhere.setAttribute( Qt::WA_DontShowOnScreen );
	QToolButton *far = new QToolButton( &elsewhere );
	far->setFocusPolicy( Qt::NoFocus );
	elsewhere.show();
	QTest::mouseClick( far, Qt::LeftButton );
	QVERIFY( edit->hasFocus() );

	qApp->removeEventFilter( &guard );
}


// the switch of the player is two segments, the one shown being lit in the color of the frame of the picture
void TestSources::monitorSwitchShowsWhatIsShown()
{
	TopWindow *w = get();
	MonitorSwitch *sw = w->switchButton;
	Source *source = addSource( "framed", 12 );
	selectSource( source );
	QVERIFY( !sw->isChecked() );
	QVERIFY( w->monitorKey.startsWith( "source" ) );

	// the color of the segment on the left, then of the one on the right
	auto lit = [&]( int x ) {
		QImage image = sw->grab().toImage();
		return QColor( image.pixel( x, sw->height() - 4 ) );
	};
	QCOMPARE( lit( 5 ).rgb(), MonitorSwitch::sourceColor().rgb() );
	QVERIFY( lit( sw->width() - 5 ).rgb() != MonitorSwitch::timelineColor().rgb() );

	// a click on a segment goes to it, a second one stays
	QTest::mouseClick( sw, Qt::LeftButton, Qt::NoModifier, QPoint( sw->width() - 5, sw->height() / 2 ) );
	QVERIFY( sw->isChecked() );
	QVERIFY( w->monitorKey.startsWith( "timeline" ) );
	QCOMPARE( lit( sw->width() - 5 ).rgb(), MonitorSwitch::timelineColor().rgb() );
	QTest::mouseClick( sw, Qt::LeftButton, Qt::NoModifier, QPoint( sw->width() - 5, sw->height() / 2 ) );
	QVERIFY( sw->isChecked() );
	QTest::mouseClick( sw, Qt::LeftButton, Qt::NoModifier, QPoint( 5, sw->height() / 2 ) );
	QVERIFY( !sw->isChecked() );

	// the key goes from one to the other
	w->switchMonitor();
	QVERIFY( sw->isChecked() );
	w->switchMonitor();
	QVERIFY( !sw->isChecked() );
	// not to a source which is not there
	sourceList()->clear();
	reset();
	sw->setChecked( true );
	w->switchMonitor();
	QVERIFY( sw->isChecked() );
}


// what is done on the timeline is shown by the player: the source of a drop, a click on a clip
void TestSources::playerShowsTheTimelineAfterDropAndClick()
{
	TopWindow *w = get();
	Timeline *timeline = w->timeline;
	Source *source = addSource( "dropped", 12 );
	// the project is not empty: no dialog for its settings
	addClip( source, 1, 100, 5 );
	selectSource( source );
	w->switchButton->setChecked( false );

	// the source is dropped on the timeline
	QScopedPointer<QMimeData> mime( w->sourcePage->activeSourceMimeData() );
	auto send = [&]( QEvent::Type type ) {
		QGraphicsSceneDragDropEvent event( type );
		event.setMimeData( mime.data() );
		event.setScenePos( timeline->tracks[0]->sceneBoundingRect().topLeft() + QPointF( 20, 5 ) );
		if ( type == QEvent::GraphicsSceneDragEnter )
			timeline->dragEnterEvent( &event );
		else if ( type == QEvent::GraphicsSceneDragMove )
			timeline->dragMoveEvent( &event );
		else
			timeline->dropEvent( &event );
	};
	send( QEvent::GraphicsSceneDragEnter );
	send( QEvent::GraphicsSceneDragMove );
	send( QEvent::GraphicsSceneDrop );
	QVERIFY( w->switchButton->isChecked() );
	QCOMPARE( w->sampler->currentScene, w->sampler->timelineScene );

	// back to the source, then a click in the timeline
	w->switchButton->setChecked( false );
	QVERIFY( !w->switchButton->isChecked() );
	QPoint inView = w->timelineView->mapFromScene( timeline->tracks[0]->sceneBoundingRect().topLeft() + QPointF( 30, 5 ) );
	QTest::mouseClick( w->timelineView->viewport(), Qt::LeftButton, Qt::NoModifier, inView );
	QVERIFY( w->switchButton->isChecked() );
	// the click of another button does not
	w->switchButton->setChecked( false );
	QTest::mouseClick( w->timelineView->viewport(), Qt::MiddleButton, Qt::NoModifier, inView );
	QVERIFY( !w->switchButton->isChecked() );
}


// the first clip dropped on an empty project asks for its settings, but only once the drag is over:
// before, the drag holds the mouse and the dialog gets no click
void TestSources::projectSettingsWaitForTheEndOfTheDrag()
{
	TopWindow *w = get();
	// the dialog is closed by the harness, which notes it
	QStringList whileDragging;

	// the drop is made while the drag runs; it ends a little later
	QTimer::singleShot( 0, [&](){ w->clipAddedToTimeline( Profile() ); } );
	QTimer::singleShot( 150, [&](){
		whileDragging = unexpectedWindows();
		QKeyEvent escape( QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier );
		QApplication::sendEvent( w, &escape );
	} );
	QVERIFY( !AppDrag::running() );
	AppDrag::exec( w, new QMimeData );
	QVERIFY( !AppDrag::running() );
	QVERIFY( whileDragging.isEmpty() );

	QStringList opened;
	for ( int i = 0; i < 100 && opened.isEmpty(); ++i ) {
		QTest::qWait( 20 );
		opened = unexpectedWindows();
	}
	QCOMPARE( opened.count(), 1 );
	QVERIFY( opened.first().contains( "ProjectProfileDialog" ) );
}
