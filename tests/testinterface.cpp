#include "testwindow.h"
#include "gui/scopes.h"
#include "timeline/timelineoverview.h"
#include "timeline/timelinegraphicsview.h"
#include "timeline/trackmargin.h"

#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QMouseEvent>
#include <QDoubleSpinBox>
#include <QWheelEvent>
#include <QSignalSpy>
#include <QTest>
#include <QScrollArea>
#include <QFileInfo>
#include <QListView>
#include <QPainter>
#include <QPixmap>
#include <QTextDocument>

#include "animation/animeditor.h"
#include "animation/animitem.h"
#include "animation/keyitem.h"
#include "engine/filtercollection.h"
#include "gui/clipboard.h"
#include "gui/effectdemo.h"
#include "gui/fxpage.h"
#include "gui/fxsettingspage.h"
#include "gui/graph.h"
#include "gui/filter/pickcolor.h"
#include "gui/addtransitiondialog.h"
#include "audioout/audiometer.h"
#include "gui/vumeter.h"
#include "gui/wheelguard.h"
#include "gui/filter/filterwidget.h"
#include "gui/grapheffectitem.h"
#include "videoout/videowidget.h"

#include "testinterface.h"
#include "testutil.h"

using namespace TestWindow;



// what a widget is sent when the pointer comes in
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#define ENTER_EVENT( name ) QEnterEvent name( QPointF( 0, 0 ), QPointF( 0, 0 ), QPointF( 0, 0 ) )
#else
#define ENTER_EVENT( name ) QEvent name( QEvent::Enter )
#endif

namespace {

QString effects( Clip *clip )
{
	QStringList list;
	for ( int i = 0; i < clip->videoFilters.count(); ++i )
		list << clip->videoFilters.at( i )->getIdentifier().mid( 2 );
	return list.join( "," );
}

// three clips, the first one with three effects, selected
struct Graphed
{
	Graphed() {
		Source *source = addSource( "graph", 300 );
		for ( int i = 0; i < 3; ++i )
			clips << addClip( source, 0, i * 20, 10 );
		for ( const char *id : { "GLSaturation", "GLBlur", "GLVignette" } )
			get()->timeline->addFilter( view( clips[0] ), id, -1 );
		set( *clips[0]->videoFilters.at( 1 ), "amount", 7.5 );
		select( clips[0] );
		graph = get()->fxPage->videoGraph;
	}
	void click( int effect, Qt::KeyboardModifiers modifiers = Qt::NoModifier ) {
		GraphEffectItem *item = graph->effectItems()[effect];
		item->lastTime = QDateTime::currentDateTime().addSecs( -10 );
		QGraphicsSceneMouseEvent press( QEvent::GraphicsSceneMousePress );
		press.setButtons( Qt::LeftButton );
		press.setButton( Qt::LeftButton );
		press.setModifiers( modifiers );
		item->mousePressEvent( &press );
		QGraphicsSceneMouseEvent release( QEvent::GraphicsSceneMouseRelease );
		release.setButton( Qt::LeftButton );
		item->mouseReleaseEvent( &release );
	}
	// what the actions of the context menu do, without opening it
	QList< QSharedPointer<Filter> > marked() {
		QList<int> indexes;
		foreach ( GraphEffectItem *item, graph->effectItems() ) {
			if ( item->isMarked() )
				indexes << item->index();
		}
		return graph->filtersAt( indexes );
	}
	QList<Clip*> clips;
	Graph *graph;
};

QString plainText( HintBar *bar )
{
	QTextDocument document;
	document.setHtml( bar->text() );
	return document.toPlainText().trimmed();
}

int highlighted( HintBar *bar ) { return bar->text().count( "#ffaa00" ); }

void key( bool press, int which, Qt::KeyboardModifiers before )
{
	QKeyEvent event( press ? QEvent::KeyPress : QEvent::KeyRelease, which, before );
	QApplication::sendEvent( get(), &event );
}

}



void TestInterface::cleanup()
{
	if ( available() )
		QCOMPARE( unexpectedWindows().join( ", " ), QString() );
}



void TestInterface::init()
{
	if ( !available() )
		QSKIP( "no OpenGL display" );
	reset();
}



void TestInterface::copyAndPasteSeveralEffects()
{
	Graphed g;
	QCOMPARE( g.graph->effectItems().count(), 3 );
	g.click( 0 );
	g.click( 2, Qt::ControlModifier );
	QVERIFY( g.graph->effectItems()[0]->isMarked() && g.graph->effectItems()[2]->isMarked() );
	emit g.graph->filterCopy( g.marked(), false );
	QCOMPARE( get()->clipboard->getFilters().count(), 2 );

	Timeline *timeline = get()->timeline;
	select( g.clips[1] );
	select( g.clips[2], true );
	timeline->editPaste( get()->clipboard );
	QCOMPARE( effects( g.clips[1] ), QString( "Saturation,Vignette" ) );
	QCOMPARE( effects( g.clips[2] ), QString( "Saturation,Vignette" ) );
	QVERIFY( g.clips[1]->videoFilters.at( 0 ) != g.clips[2]->videoFilters.at( 0 ) );
	QCOMPARE( timeline->selectedItems.count(), 2 );
	get()->undoGroup.activeStack()->undo();
	QVERIFY( effects( g.clips[1] ).isEmpty() && effects( g.clips[2] ).isEmpty() );

	select( g.clips[0] );
	emit g.graph->filterCopy( g.graph->filtersAt( QList<int>() << 0 << 1 << 2 ), false );
	select( g.clips[1] );
	timeline->editPaste( get()->clipboard );
	QCOMPARE( effects( g.clips[1] ), QString( "Saturation,Blur,Vignette" ) );
	QCOMPARE( param( *g.clips[1]->videoFilters.at( 1 ), "amount" )->value.toDouble(), 7.5 );
}



void TestInterface::deleteSeveralEffects()
{
	Graphed g;
	g.click( 0 );
	g.click( 2, Qt::ControlModifier );
	emit g.graph->filtersDeleted( g.clips[0], g.marked() );
	QCOMPARE( effects( g.clips[0] ), QString( "Blur" ) );
	// one undo puts them back at their places
	get()->undoGroup.activeStack()->undo();
	QCOMPARE( effects( g.clips[0] ), QString( "Saturation,Blur,Vignette" ) );
	// a plain click clears the marks
	g.click( 0, Qt::ControlModifier );
	g.click( 1 );
	QVERIFY( g.marked().isEmpty() );
}



void TestInterface::deleteKeyForTheEffects()
{
	Graphed g;
	TopWindow *w = get();
	FxPage *page = w->fxPage;
	w->stackedWidget->setCurrentWidget( page );
	QGraphicsView *view = page->findChild<QGraphicsView*>( "videoGraphView" );
	// as a click of the mouse, which the window sees
	auto press = []( QWidget *widget, QPoint at = QPoint( 5, 5 ) ) {
		QTest::mouseClick( widget, Qt::LeftButton, Qt::NoModifier, at );
	};
	auto onEffect = [&]( int effect ) {
		GraphEffectItem *item = g.graph->effectItems()[effect];
		item->lastTime = QDateTime::currentDateTime().addSecs( -10 );
		press( view->viewport(), view->mapFromScene( item->sceneBoundingRect().center() ) );
	};
	auto clips = [&]() { return w->sampler->getCurrentScene()->tracks.at( 0 )->clipCount(); };
	view->resize( 140, 400 );
	view->grab();

	g.click( 1 );
	QVERIFY( !page->hasKeys() );

	// after a click in the effects, Delete is for them
	onEffect( 1 );
	QVERIFY( page->hasKeys() );
	pressDelete();
	QCOMPARE( effects( g.clips[0] ), QString( "Saturation,Vignette" ) );
	QCOMPARE( clips(), 3 );
	QTest::qWait( 50 );
	pressDelete();
	QTest::qWait( 50 );
	pressDelete();
	QTest::qWait( 50 );
	// never the clip, even with no effect left
	pressDelete();
	QVERIFY( effects( g.clips[0] ).isEmpty() );
	QCOMPARE( clips(), 3 );
	for ( int i = 0; i < 3; ++i )
		w->undoGroup.activeStack()->undo();
	QCOMPARE( effects( g.clips[0] ), QString( "Saturation,Blur,Vignette" ) );

	// the settings too
	press( w->timelineView->viewport() );
	QVERIFY( !page->hasKeys() );
	select( g.clips[0] );
	press( page->findChild<QScrollArea*>( "videoEffectsWidget" )->viewport() );
	QVERIFY( page->hasKeys() );

	// back on the timeline, it is for the clips
	press( w->timelineView->viewport() );
	select( g.clips[1] );
	pressDelete();
	QCOMPARE( clips(), 2 );
	// and with Shift it always is
	select( g.clips[0] );
	onEffect( 0 );
	pressDelete( Qt::ShiftModifier );
	QCOMPARE( clips(), 1 );
}



// an effect with a name of two lines does not make room for two lines under the others: each has the room of its own name,
// and the arrows between them are the same
void TestInterface::effectsTakeTheRoomOfTheirOwnName()
{
	Graphed g;
	// the effect of the library with the longest name
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QString longest;
	double most = 0;
	for ( const FilterEntry &entry : fc->videoFilters ) {
		QSharedPointer<Filter> f = fc->createVideoFilter( entry.identifier );
		if ( f.isNull() )
			continue;
		double h = GraphEffectItem::heightFor( f->getFilterName() );
		if ( h > most ) {
			most = h;
			longest = entry.identifier;
		}
	}
	const double oneLine = GraphEffectItem::heightFor( "M" );
	if ( most <= oneLine )
		QSKIP( "no effect with a name of two lines" );
	// in the middle of the three which have one line
	get()->timeline->addFilter( view( g.clips[0] ), longest.toLatin1().data(), 1 );
	QTest::qWait( 50 );

	QList<GraphEffectItem*> items = g.graph->effectItems();
	QCOMPARE( items.count(), 4 );
	int tall = 0;
	for ( GraphEffectItem *item : items ) {
		if ( item->rect().height() > oneLine + 1 )
			++tall;
		else
			QCOMPARE( item->rect().height(), oneLine );
	}
	QCOMPARE( tall, 1 );
	QVERIFY( items[1]->rect().height() > oneLine + 1 );
	// the same space under each one, whatever its height
	double gap = items[1]->y() - ( items[0]->y() + items[0]->rect().height() );
	QVERIFY( gap > 0 && gap < 40 );
	for ( int i = 1; i + 1 < items.count(); ++i ) {
		double next = items[i + 1]->y() - ( items[i]->y() + items[i]->rect().height() );
		QVERIFY2( qAbs( next - gap ) < 0.01, qPrintable( QString( "after %1: %2, not %3" ).arg( i ).arg( next ).arg( gap ) ) );
	}
}



void TestInterface::effectsCanBeDisabled()
{
	Graphed g;
	Clip *clip = g.clips[0];
	auto rendered = [&]() {
		QStringList list;
		foreach ( QSharedPointer<GLFilter> f, clip->videoFilters.getCurrentFilters( clip->position(), 40000 ) )
			list << f->getIdentifier().mid( 2 );
		return list.join( "," );
	};
	// with the pointer on the dot of the effect
	auto dot = [&]( int effect ) {
		GraphEffectItem *item = g.graph->effectItems()[effect];
		QGraphicsSceneMouseEvent press( QEvent::GraphicsSceneMousePress );
		press.setButtons( Qt::LeftButton );
		press.setButton( Qt::LeftButton );
		press.setPos( GraphEffectItem::dotRect().center() );
		item->mousePressEvent( &press );
		QGraphicsSceneMouseEvent release( QEvent::GraphicsSceneMouseRelease );
		release.setButton( Qt::LeftButton );
		item->mouseReleaseEvent( &release );
		QTest::qWait( 20 );
	};
	g.click( 2 );
	QCOMPARE( rendered(), QString( "Saturation,Blur,Vignette" ) );

	// disabled: still there, not rendered, and the selection stays
	dot( 1 );
	QCOMPARE( effects( clip ), QString( "Saturation,Blur,Vignette" ) );
	QCOMPARE( rendered(), QString( "Saturation,Vignette" ) );
	QVERIFY( g.graph->effectItems()[1]->isBypassed() );
	QCOMPARE( clip->videoFilters.currentIndex(), 2 );
	QVERIFY( g.graph->effectItems()[2]->isSelected() );
	get()->undoGroup.activeStack()->undo();
	QCOMPARE( rendered(), QString( "Saturation,Blur,Vignette" ) );
	QVERIFY( !g.graph->effectItems()[1]->isBypassed() );
	get()->undoGroup.activeStack()->redo();
	QCOMPARE( rendered(), QString( "Saturation,Vignette" ) );

	// kept by a copy, a split and the project
	emit g.graph->filterCopy( g.graph->filtersAt( QList<int>() << 1 ), false );
	select( g.clips[1] );
	get()->timeline->editPaste( get()->clipboard );
	QVERIFY( g.clips[1]->videoFilters.at( 0 )->isBypassed() );
	Clip *copy = get()->sampler->getCurrentScene()->duplicateClip( clip );
	QVERIFY( copy->videoFilters.at( 1 )->isBypassed() && !copy->videoFilters.at( 0 )->isBypassed() );
	delete copy;
	select( clip );
	get()->timeline->setCursorPos( 5 * SECONDS, false );
	get()->timeline->splitCurrentClip();
	Clip *second = get()->sampler->getCurrentScene()->tracks.at( 0 )->clipAt( 1 );
	QVERIFY( second->position() == 5 * SECONDS && second->videoFilters.at( 1 )->isBypassed() );
	get()->undoGroup.activeStack()->undo();

	// and enabled again by the dot
	select( clip );
	dot( 1 );
	QCOMPARE( rendered(), QString( "Saturation,Blur,Vignette" ) );

	HintBar *bar = get()->hintBar;
	ENTER_EVENT( enter );
	QApplication::sendEvent( get()->fxPage->findChild<QWidget*>( "videoGraphView" ), &enter );
	QVERIFY( plainText( bar ).contains( "disable or enable" ) );
}



void TestInterface::doubleClickAddsAnEffect()
{
	Graphed g;
	FxPage *page = get()->fxPage;
	QListView *list = page->findChild<QListView*>( "videoEffectsListView" );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	int vignette = 0;
	while ( fc->videoFilters.at( vignette ).identifier != "GLVignette" )
		++vignette;
	emit list->doubleClicked( list->model()->index( vignette, 0 ) );
	QCOMPARE( effects( g.clips[0] ), QString( "Saturation,Blur,Vignette,Vignette" ) );
	// nothing without a clip
	get()->timeline->itemSelected( NULL );
	emit list->doubleClicked( list->model()->index( vignette, 0 ) );
	QCOMPARE( effects( g.clips[0] ), QString( "Saturation,Blur,Vignette,Vignette" ) );

	HintBar *bar = get()->hintBar;
	ENTER_EVENT( enter );
	QApplication::sendEvent( list, &enter );
	QVERIFY( plainText( bar ).contains( "after the others" ) );
}



void TestInterface::demonstrationInThePlayer()
{
	Graphed g;
	TopWindow *w = get();
	FxPage *page = w->fxPage;
	w->stackedWidget->setCurrentWidget( page );
	QListView *list = page->findChild<QListView*>( "videoEffectsListView" );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	auto index = [&]( const QString &id ) {
		int i = 0;
		while ( fc->videoFilters.at( i ).identifier != id )
			++i;
		return list->model()->index( i, 0 );
	};
	// what the preview plays
	auto played = [&]() {
		QStringList names;
		Clip *clip = w->sampler->preview->tracks[0]->clipAt( 0 );
		for ( int i = 0; clip && i < clip->videoFilters.count(); ++i )
			names << clip->videoFilters.at( i )->getIdentifier().mid( 2 );
		return names.join( "," );
	};
	QVERIFY( w->switchButton->isChecked() );

	emit list->clicked( index( "GLBlur" ) );
	QVERIFY( w->demo && w->sampler->previewMode() && !w->switchButton->isChecked() );
	QCOMPARE( played(), QString( "Blur" ) );
	QVERIFY( !w->inButton->isEnabled() );
	// the picture alone first, the effect then
	Clip *clip = w->sampler->preview->tracks[0]->clipAt( 0 );
	QVERIFY( clip->videoFilters.getCurrentFilters( 0.5 * SECONDS, 40000 ).isEmpty() );
	QCOMPARE( clip->videoFilters.getCurrentFilters( 3 * SECONDS, 40000 ).count(), 1 );
	// the clip of the timeline has not got it
	QCOMPARE( effects( g.clips[0] ), QString( "Saturation,Blur,Vignette" ) );
	// another one
	emit list->clicked( index( "GLBackgroundColor" ) );
	QCOMPARE( played(), QString( "Size,BackgroundColor" ) );

	// a click on the timeline gives it back
	QTest::mouseClick( w->timelineView->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint( 5, 5 ) );
	QVERIFY( !w->demo && w->switchButton->isChecked() && !w->sampler->previewMode() );
	// as does adding the effect
	emit list->clicked( index( "GLVignette" ) );
	emit list->doubleClicked( index( "GLVignette" ) );
	QVERIFY( !w->demo && w->switchButton->isChecked() );
	QCOMPARE( effects( g.clips[0] ), QString( "Saturation,Blur,Vignette,Vignette" ) );
	// a still picture saying that there is nothing to show of these ones
	emit list->clicked( index( "GLStabilize" ) );
	QVERIFY( w->demo && !w->demoLoop->isRunning() );
	QCOMPARE( played(), QString( "Contrast,OverlayText" ) );
	QVERIFY( param( *w->sampler->preview->tracks[0]->clipAt( 0 )->videoFilters.at( 1 ), "text" )->value.toString().contains( "Stabilize" ) );
	// the audio ones are heard: the sound on a track under the picture, without
	// then with the effect, the music on another one for the ducking
	QListView *audio = page->findChild<QListView*>( "audioEffectsListView" );
	auto heard = [&]( const QString &id ) {
		int i = 0;
		while ( fc->audioFilters.at( i ).identifier != id )
			++i;
		emit audio->clicked( audio->model()->index( i, 0 ) );
		QStringList tracks;
		Scene *preview = w->sampler->preview;
		for ( int t = 1; t < preview->tracks.count(); ++t ) {
			Clip *c = preview->tracks[t]->clipAt( 0 );
			QString name = QFileInfo( c->sourcePath() ).fileName();
			for ( int k = 0; k < c->audioFilters.count(); ++k )
				name += " " + c->audioFilters.at( k )->getIdentifier();
			tracks << name;
		}
		return tracks.join( ", " );
	};
	QCOMPARE( heard( "AudioDenoise" ), QString( "voice_noisy.m4a AudioDenoise" ) );
	QCOMPARE( played(), QString( "OverlayText,OverlayText" ) );
	QCOMPARE( w->demoLength, 16.4 * SECONDS );
	QCOMPARE( heard( "AudioDucker" ), QString( "voice_gaps.m4a, music.m4a AudioDucker" ) );
	QCOMPARE( heard( "AudioVolume" ), QString( "voice.m4a AudioVolume" ) );
	// a video one has no sound left under it
	emit list->clicked( index( "GLBlur" ) );
	QCOMPARE( w->sampler->preview->tracks.count(), 1 );
	QCOMPARE( w->demoLength, 5 * SECONDS );
	QTest::mouseClick( w->timelineView->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint( 5, 5 ) );
	QVERIFY( !w->demo && w->switchButton->isChecked() );

	// from the preview of a source, back to it
	Source *source = addSource( "behind", 12 );
	selectSource( source );
	w->stackedWidget->setCurrentWidget( page );
	const double pts = w->sourcePage->currentPtsActiveSource();
	emit list->clicked( index( "GLBlur" ) );
	QVERIFY( w->demo );
	// what the demonstration shows does not move the source
	w->currentFramePts( 3 * SECONDS );
	QCOMPARE( w->sourcePage->currentPtsActiveSource(), pts );
	QTest::mouseClick( page->findChild<QWidget*>( "videoGraphView" ), Qt::LeftButton );
	QVERIFY( !w->demo && !w->switchButton->isChecked() );
	QCOMPARE( w->sampler->preview->tracks[0]->clipAt( 0 )->getSource(), source );

	// a new project ends it
	emit list->clicked( index( "GLBlur" ) );
	reset();
	QVERIFY( !w->demo && w->switchButton->isChecked() );
}



void TestInterface::statusBarOverTheTimeline()
{
	HintBar *bar = get()->hintBar;
	Source *source = addSource( "hovered", 300 );
	Clip *clip = addClip( source, 0, 0, 20 );
	ClipViewItem *item = view( clip );
	auto hover = [&]( double x ) {
		QGraphicsSceneHoverEvent event( QEvent::GraphicsSceneHoverMove );
		event.setPos( QPointF( x, 10 ) );
		item->hoverMoveEvent( &event );
	};
	QVERIFY( plainText( bar ).isEmpty() );
	hover( item->rect().width() / 2 );
	QVERIFY( plainText( bar ).contains( "on all tracks" ) );
	QCOMPARE( highlighted( bar ), 0 );
	// the gesture of the keys held is lit
	key( true, Qt::Key_Shift, Qt::NoModifier );
	QVERIFY( highlighted( bar ) > 0 );
	key( false, Qt::Key_Shift, Qt::ShiftModifier );
	QCOMPARE( highlighted( bar ), 0 );
	hover( 1 );
	QVERIFY( plainText( bar ).contains( "shorten" ) );
	QGraphicsSceneHoverEvent leave( QEvent::GraphicsSceneHoverLeave );
	item->hoverLeaveEvent( &leave );
	QVERIFY( plainText( bar ).isEmpty() );
	QGraphicsSceneHoverEvent over( QEvent::GraphicsSceneHoverMove );
	get()->timeline->tracks[0]->hoverMoveEvent( &over );
	QVERIFY( plainText( bar ).contains( "rectangle" ) );
	get()->timeline->ruler->hoverMoveEvent( &over );
	QVERIFY( plainText( bar ).contains( "I / O" ) );
	ENTER_EVENT( enter );
	QApplication::sendEvent( get()->timelineView->trackMargin(), &enter );
	QVERIFY( plainText( bar ).contains( "active track" ) );
	QApplication::sendEvent( get()->timelineOverview, &enter );
	QVERIFY( plainText( bar ).contains( "frame" ) );
}



void TestInterface::statusBarElsewhere()
{
	HintBar *bar = get()->hintBar;
	QWidget *graph = get()->fxPage->findChild<QWidget*>( "videoGraphView" );
	ENTER_EVENT( enter );
	QEvent leave( QEvent::Leave );
	QApplication::sendEvent( graph, &enter );
	QVERIFY( plainText( bar ).contains( "effects" ) );
	QApplication::sendEvent( graph, &leave );
	QVERIFY( plainText( bar ).isEmpty() );

	Source *source = addSource( "previewed", 12 );
	selectSource( source );
	QApplication::sendEvent( get()->vw, &enter );
	QVERIFY( plainText( bar ).contains( "I / O" ) );
	QApplication::sendEvent( get()->vw, &leave );

	// the animation editor: its graph, a key, and the first one
	AnimItem *item = get()->animEditor->animItem;
	KeyItem first( item ), middle( item ), last( item );
	item->keys << &first << &middle << &last;
	QGraphicsSceneHoverEvent move( QEvent::GraphicsSceneHoverMove );
	item->hoverMoveEvent( &move );
	QVERIFY( plainText( bar ).contains( "add a key" ) );
	middle.hoverMoveEvent( &move );
	QVERIFY( plainText( bar ).contains( "time" ) );
	first.hoverMoveEvent( &move );
	QVERIFY( plainText( bar ).contains( "value" ) && !plainText( bar ).contains( "time" ) );
	item->keys.clear();
	first.setParentItem( NULL );
	middle.setParentItem( NULL );
	last.setParentItem( NULL );
	get()->quitEditor();
	QVERIFY( plainText( bar ).isEmpty() );
}



// the view of the animation editor is the one of the timeline, without its margin
// for the active track, which takes a timeline for its scene
void TestInterface::animationEditorIsDrawn()
{
	AnimEditor *editor = get()->animEditor;
	QVERIFY( editor->graphicsView->viewportMargins() == QMargins() );
	QVERIFY( !editor->graphicsView->trackMargin() );
	editor->resize( 600, 300 );
	QPixmap picture = editor->grab();
	QVERIFY( !picture.isNull() );
	// the timeline has its margin
	QVERIFY( get()->timelineView->viewportMargins().left() == TRACKMARGINWIDTH );
	QVERIFY( get()->timelineView->trackMargin() );
}



// as on the timeline: Shift and a drag draw the rectangle, Ctrl and Shift add to the selection
void TestInterface::animationEditorSelectsWithARectangle()
{
	AnimItem *item = get()->animEditor->animItem;
	Parameter param;
	item->currentParam = &param;
	KeyItem a( item ), b( item ), c( item );
	a.setPos( 20, 20 );
	b.setPos( 60, 20 );
	c.setPos( 100, 20 );
	item->keys << &a << &b << &c;

	auto drag = [&]( Qt::KeyboardModifiers modifiers, QPointF from, QPointF to ) {
		QGraphicsSceneMouseEvent press( QEvent::GraphicsSceneMousePress ), move( QEvent::GraphicsSceneMouseMove ), release( QEvent::GraphicsSceneMouseRelease );
		foreach ( QGraphicsSceneMouseEvent *e, QList<QGraphicsSceneMouseEvent*>() << &press << &move << &release ) {
			e->setButton( Qt::LeftButton );
			e->setButtons( Qt::LeftButton );
			e->setModifiers( modifiers );
		}
		press.setScenePos( from );
		move.setScenePos( to );
		release.setScenePos( to );
		item->mousePressEvent( &press );
		item->mouseMoveEvent( &move );
		item->mouseReleaseEvent( &release );
	};

	// Shift: the keys of the rectangle
	drag( Qt::ShiftModifier, QPointF( 10, 10 ), QPointF( 70, 40 ) );
	QCOMPARE( item->marked, QSet<int>() << 0 << 1 );
	// a new rectangle replaces the selection
	drag( Qt::ShiftModifier, QPointF( 90, 10 ), QPointF( 120, 40 ) );
	QCOMPARE( item->marked, QSet<int>() << 2 );
	// Ctrl and Shift: added to it
	drag( Qt::ControlModifier | Qt::ShiftModifier, QPointF( 10, 10 ), QPointF( 30, 40 ) );
	QCOMPARE( item->marked, QSet<int>() << 0 << 2 );
	// Ctrl alone is no rectangle any more
	item->clearMarks();
	drag( Qt::ControlModifier, QPointF( 10, 10 ), QPointF( 120, 40 ) );
	QVERIFY( item->marked.isEmpty() );

	item->keys.clear();
	a.setParentItem( NULL );
	b.setParentItem( NULL );
	c.setParentItem( NULL );
	item->currentParam = NULL;
}



void TestInterface::cropHandlesOnTheVideo()
{
	// the video widget, given the frame the composer would
	const int W = 1280, H = 720;
	VideoWidget video;
	video.resize( 640, 360 );
	video.right = 1;
	video.playing = false;
	QSharedPointer<GLFilter> crop = FilterCollection::getGlobalInstance()->createVideoFilter( "GLCrop" ).staticCast<GLFilter>();
	crop->setLength( SECONDS );
	crop->enableOVD( true );
	Profile profile;
	// never freed: the engine owns and recycles its frames, here there is none
	Frame *frame = new Frame( NULL ), *input = new Frame( NULL );
	frame->glWidth = W;
	frame->glHeight = H;
	frame->glSAR = 1;
	frame->sample = new ProjectSample();
	FrameSample *frameSample = new FrameSample();
	frame->sample->frames.append( frameSample );
	frameSample->frame = input;
	frameSample->videoFilters.append( crop );
	video.lastFrame = frame;
	QList<Effect*> effects = crop->getMovitEffects();

	auto draw = [&]() {
		input->glWidth = W;
		input->glHeight = H;
		input->glSAR = 1;
		input->glOVD = 0;
		input->glOVDTransformList.clear();
		input->editing = true;
		crop->process( effects, 0, input, &profile );
		QImage image( 640, 360, QImage::Format_RGB32 );
		image.fill( QColor( 120, 160, 90 ) );
		QPainter painter( &image );
		video.drawOVD( &painter, false );
		return image;
	};
	auto mouse = [&]( QEvent::Type type, QPointF at, Qt::KeyboardModifiers modifiers ) {
		QMouseEvent event( type, at, at, type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
			type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, modifiers );
		if ( type == QEvent::MouseButtonPress )
			video.mousePressEvent( &event );
		else if ( type == QEvent::MouseMove )
			video.mouseMoveEvent( &event );
		else
			video.mouseReleaseEvent( &event );
	};
	QObject::connect( &video, &VideoWidget::ovdUpdateSignal, []( QList<OVDUpdateMessage> messages ) {
		for ( auto &m : messages )
			m.filter->ovdUpdate( m.messageType, m.values );
	} );
	auto drag = [&]( QPointF from, QPointF to, Qt::KeyboardModifiers modifiers = Qt::NoModifier ) {
		draw();
		mouse( QEvent::MouseMove, from, modifiers );
		mouse( QEvent::MouseButtonPress, from, modifiers );
		for ( int i = 1; i <= 5; ++i ) {
			mouse( QEvent::MouseMove, from + (to - from) * i / 5.0, modifiers );
			draw();
		}
		mouse( QEvent::MouseButtonRelease, to, modifiers );
	};
	auto edge = [&]( const char *id ) { return param( *crop, id )->value.toDouble(); };

	// each drag of a handle is told, to be a step of the history
	int started = 0, finished = 0;
	QObject::connect( &video, &VideoWidget::ovdDragStarted, [&]( QSharedPointer<GLFilter> ) { ++started; } );
	QObject::connect( &video, &VideoWidget::ovdDragFinished, [&]() { ++finished; } );
	// widget pixels are half image pixels
	drag( QPointF( 0, 180 ), QPointF( 160, 180 ) );
	QCOMPARE( started, 1 );
	QCOMPARE( finished, 1 );
	QVERIFY( qAbs( edge( "left" ) - 25 ) < 0.5 );
	QImage image = draw();
	QVERIFY( qGreen( image.pixel( 60, 180 ) ) < 90 );
	QCOMPARE( qGreen( image.pixel( 400, 180 ) ), 160 );
	drag( QPointF( 639.5, 0.5 ), QPointF( 560, 45 ) );
	QVERIFY( qAbs( edge( "right" ) - 12.5 ) < 0.5 && qAbs( edge( "top" ) - 12.5 ) < 0.5 );
	// inside: the frame moves, keeping its size
	double width = 100 - edge( "left" ) - edge( "right" );
	drag( QPointF( 360, 200 ), QPointF( 5, 5 ) );
	QVERIFY( edge( "left" ) < 0.01 && edge( "top" ) < 0.01 );
	QVERIFY( qAbs( 100 - edge( "left" ) - edge( "right" ) - width ) < 0.01 );
	video.lastFrame = NULL;
}



// zoomed, the view shows the picture larger: the handles follow, and the same move of the mouse is a smaller one in the picture
void TestInterface::viewOfThePlayerIsZoomed()
{
	// the video widget, given the frame the composer would
	const int W = 1280, H = 720;
	VideoWidget video;
	video.resize( 640, 360 );
	video.right = 1;
	video.playing = false;
	QSharedPointer<GLFilter> crop = FilterCollection::getGlobalInstance()->createVideoFilter( "GLCrop" ).staticCast<GLFilter>();
	crop->setLength( SECONDS );
	crop->enableOVD( true );
	Profile profile;
	// never freed: the engine owns and recycles its frames, here there is none
	Frame *frame = new Frame( NULL ), *input = new Frame( NULL );
	frame->glWidth = W;
	frame->glHeight = H;
	frame->glSAR = 1;
	frame->sample = new ProjectSample();
	FrameSample *frameSample = new FrameSample();
	frame->sample->frames.append( frameSample );
	frameSample->frame = input;
	frameSample->videoFilters.append( crop );
	video.lastFrame = frame;
	QList<Effect*> effects = crop->getMovitEffects();

	auto draw = [&]() {
		input->glWidth = W;
		input->glHeight = H;
		input->glSAR = 1;
		input->glOVD = 0;
		input->glOVDTransformList.clear();
		input->editing = true;
		crop->process( effects, 0, input, &profile );
		QImage image( 640, 360, QImage::Format_RGB32 );
		image.fill( QColor( 120, 160, 90 ) );
		QPainter painter( &image );
		video.drawOVD( &painter, false );
		return image;
	};
	auto mouse = [&]( QEvent::Type type, QPointF at, Qt::KeyboardModifiers modifiers ) {
		QMouseEvent event( type, at, at, type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
			type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, modifiers );
		if ( type == QEvent::MouseButtonPress )
			video.mousePressEvent( &event );
		else if ( type == QEvent::MouseMove )
			video.mouseMoveEvent( &event );
		else
			video.mouseReleaseEvent( &event );
	};
	QObject::connect( &video, &VideoWidget::ovdUpdateSignal, []( QList<OVDUpdateMessage> messages ) {
		for ( auto &m : messages )
			m.filter->ovdUpdate( m.messageType, m.values );
	} );
	auto drag = [&]( QPointF from, QPointF to, Qt::KeyboardModifiers modifiers = Qt::NoModifier ) {
		draw();
		mouse( QEvent::MouseMove, from, modifiers );
		mouse( QEvent::MouseButtonPress, from, modifiers );
		for ( int i = 1; i <= 5; ++i ) {
			mouse( QEvent::MouseMove, from + (to - from) * i / 5.0, modifiers );
			draw();
		}
		mouse( QEvent::MouseButtonRelease, to, modifiers );
	};
	auto edge = [&]( const char *id ) { return param( *crop, id )->value.toDouble(); };

	int seeks = 0;
	QObject::connect( &video, &VideoWidget::wheelSeek, [&]( int ) { ++seeks; } );
	auto wheel = [&]( int delta, QPointF at, Qt::KeyboardModifiers modifiers ) {
		QWheelEvent event( at, at, QPoint(), QPoint( 0, delta ), Qt::NoButton, modifiers, Qt::NoScrollPhase, false );
		video.wheelEvent( &event );
	};
	// the wheel alone steps, with Shift it zooms
	wheel( 120, QPointF( 320, 180 ), Qt::NoModifier );
	QCOMPARE( seeks, 1 );
	QCOMPARE( video.viewZoom(), 1.0 );
	wheel( 120, QPointF( 320, 180 ), Qt::ShiftModifier );
	QCOMPARE( seeks, 1 );
	QCOMPARE( video.viewZoom(), 1.25 );
	// between the whole picture and eight times
	wheel( -1200, QPointF( 320, 180 ), Qt::ShiftModifier );
	QCOMPARE( video.viewZoom(), 1.0 );
	wheel( 12000, QPointF( 320, 180 ), Qt::ShiftModifier );
	QCOMPARE( video.viewZoom(), 8.0 );
	video.resetView();

	// twice as large, what is under the pointer stays there: the left side of the picture
	video.zoomView( 2.0, QPointF( 0, 180 ) );
	QCOMPARE( video.viewCenter(), QPointF( 640, 180 ) );
	// now a pixel of the widget is one of the picture: half as far as without zoom
	drag( QPointF( 0, 180 ), QPointF( 160, 180 ) );
	QVERIFY( qAbs( edge( "left" ) - 12.5 ) < 0.5 );
	QImage image = draw();
	QVERIFY( qGreen( image.pixel( 60, 180 ) ) < 90 );
	QCOMPARE( qGreen( image.pixel( 400, 180 ) ), 160 );

	// a drag with Shift moves the view, not further than the picture, even from a handle
	double left = edge( "left" );
	drag( QPointF( 300, 180 ), QPointF( 200, 150 ), Qt::ShiftModifier );
	QCOMPARE( video.viewCenter(), QPointF( 540, 150 ) );
	QCOMPARE( video.viewZoom(), 2.0 );
	drag( QPointF( 300, 180 ), QPointF( 3000, 3000 ), Qt::ShiftModifier );
	QCOMPARE( video.viewCenter(), QPointF( 640, 360 ) );
	QCOMPARE( edge( "left" ), left );
	// a click with Shift shows the whole picture again
	mouse( QEvent::MouseButtonPress, QPointF( 300, 180 ), Qt::ShiftModifier );
	mouse( QEvent::MouseButtonRelease, QPointF( 300, 180 ), Qt::ShiftModifier );
	QCOMPARE( video.viewZoom(), 1.0 );
	QCOMPARE( video.viewCenter(), QPointF( 320, 180 ) );
	video.lastFrame = NULL;
}



void TestInterface::optionsAreSavedAsTheyChange()
{
	TopWindow *w = get();
	const QString key = "MainWindowGeometry/waveforms";
	bool shown = w->waveformAction->isChecked();
	// without closing the window
	w->waveformAction->setChecked( !shown );
	QTRY_COMPARE_WITH_TIMEOUT( w->appConfig.value( key, shown ).toBool(), !shown, 5000 );
	w->waveformAction->setChecked( shown );
	QTRY_COMPARE_WITH_TIMEOUT( w->appConfig.value( key ).toBool(), shown, 5000 );
}



void TestInterface::scopesAreStackedWhenChecked()
{
	// not shown: its timer would read the video back
	ScopePanel *panel = new ScopePanel( get()->vw );
	// one, the histogram, at first
	panel->setTypes( QList<int>() );
	QCOMPARE( panel->types(), QList<int>() << ScopeView::HISTOGRAM );

	// the ones checked in the list are shown, one above the other
	panel->resize( 400, 800 );
	QImage image( 480, 270, QImage::Format_RGB32 );
	for ( int y = 0; y < 270; ++y ) {
		for ( int x = 0; x < 480; ++x )
			image.setPixel( x, y, qRgb( x * 255 / 480, y * 255 / 270, 120 ) );
	}
	panel->checks[ScopeView::PARADE]->setChecked( true );
	panel->checks[ScopeView::VECTORSCOPE]->setChecked( true );
	QCOMPARE( panel->types(), QList<int>() << ScopeView::HISTOGRAM << ScopeView::PARADE << ScopeView::VECTORSCOPE );
	panel->layout()->setGeometry( QRect( 0, 0, 400, 800 ) );
	for ( int i = 0; i < 4; ++i ) {
		panel->views[i]->setImage( image );
		QCOMPARE( panel->views[i]->isVisibleTo( panel ), panel->checks[i]->isChecked() );
	}
	// above each other: the first shown is the highest, and they do not overlap
	QVERIFY( panel->views[ScopeView::HISTOGRAM]->y() < panel->views[ScopeView::PARADE]->y() );
	QVERIFY( panel->views[ScopeView::PARADE]->y() + panel->views[ScopeView::PARADE]->height() <= panel->views[ScopeView::VECTORSCOPE]->y() );
	QVERIFY( panel->views[ScopeView::PARADE]->height() >= 140 );

	// one is always shown
	panel->checks[ScopeView::PARADE]->setChecked( false );
	panel->checks[ScopeView::VECTORSCOPE]->setChecked( false );
	panel->checks[ScopeView::HISTOGRAM]->setChecked( false );
	QCOMPARE( panel->types(), QList<int>() << ScopeView::HISTOGRAM );

	// kept as they are chosen
	panel->setTypes( QList<int>() << 3 << 1 );
	QCOMPARE( panel->types(), QList<int>() << 1 << 3 );
	panel->setTypes( QList<int>() << 7 );
	QCOMPARE( panel->types(), QList<int>() << ScopeView::HISTOGRAM );
	delete panel;
}



void TestInterface::wheelDoesNotChangeTheSettingsOfAnEffect()
{
	WheelGuard guard;
	qApp->installEventFilter( &guard );
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLBlur" );
	QVERIFY( !f.isNull() );
	FilterWidget fw( 0, 0, f );
	QList<QDoubleSpinBox*> spins = fw.findChildren<QDoubleSpinBox*>();
	QVERIFY( !spins.isEmpty() );
	QDoubleSpinBox *spin = spins.first();
	spin->setFocusPolicy( Qt::WheelFocus );
	double before = spin->value();
	QWheelEvent wheel( QPointF( 3, 3 ), QPointF( 3, 3 ), QPoint(), QPoint( 0, 120 ), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false );
	QApplication::sendEvent( spin, &wheel );
	QCOMPARE( spin->value(), before );

	// the same field outside of the effects is turned by the wheel
	QDoubleSpinBox alone;
	alone.setRange( 0, 100 );
	alone.setValue( 50 );
	QWheelEvent wheel2( QPointF( 3, 3 ), QPointF( 3, 3 ), QPoint(), QPoint( 0, 120 ), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false );
	QApplication::sendEvent( &alone, &wheel2 );
	QVERIFY( alone.value() > 50 );
	qApp->removeEventFilter( &guard );
}



// a chroma key which hides the color to take would leave nothing to click on
void TestInterface::colorTakenOnTheVideoSeesThePictureWithoutTheEffect()
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLChromaKey" );
	QVERIFY( !f.isNull() );
	FilterWidget fw( 0, 0, f );
	QList<PickColor*> pickers = fw.findChildren<PickColor*>();
	QVERIFY( !pickers.isEmpty() );
	QPushButton *pick = 0;
	foreach ( QPushButton *b, pickers.first()->findChildren<QPushButton*>() ) {
		if ( b->isCheckable() )
			pick = b;
	}
	if ( !pick ) {
		// the buttons belong to the layout of the widget, not to its children
		foreach ( QPushButton *b, fw.findChildren<QPushButton*>() ) {
			if ( b->isCheckable() )
				pick = b;
		}
	}
	QVERIFY( pick );
	QVERIFY( !f->isBypassed() );
	pick->setChecked( true );
	QVERIFY( f->isBypassed() );
	pick->setChecked( false );
	QVERIFY( !f->isBypassed() );

	// an effect which the user turned off stays off
	f->setBypassed( true );
	pick->setChecked( true );
	pick->setChecked( false );
	QVERIFY( f->isBypassed() );
}



// the transitions to choose from are on the page of the transitions, not on the one of the effects
void TestInterface::transitionLibraryIsOnTheTransitionsPage()
{
	TopWindow *w = get();
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QTabWidget *effectTabs = w->fxPage->findChild<QTabWidget*>();
	QVERIFY( effectTabs );
	for ( int i = 0; i < effectTabs->count(); ++i )
		QVERIFY( effectTabs->tabText( i ) != w->fxPage->tr( "Transitions" ) );
	// the lists of the effects, picture and sound, and no more
	int dragged = 0;
	foreach ( QListView *v, w->fxPage->findChildren<QListView*>() )
		dragged += v->dragEnabled();
	QCOMPARE( dragged, 2 );

	FxSettingsPage *page = w->fxSettingsPage;
	QTabWidget *tabs = page->findChild<QTabWidget*>();
	QVERIFY( tabs );
	QCOMPARE( tabs->count(), 2 );
	// the library, when no transition is selected
	page->clipSelected( NULL );
	QCOMPARE( tabs->currentIndex(), 0 );
	// (the lists of the combo boxes are not those to drag from)
	QList<QListView*> lists;
	foreach ( QListView *v, page->findChildren<QListView*>() ) {
		if ( v->dragEnabled() )
			lists << v;
	}
	QCOMPARE( lists.count(), 2 );
	QCOMPARE( lists[0]->model()->rowCount(), fc->videoTransitions.count() );
	QCOMPARE( lists[1]->model()->rowCount(), fc->audioTransitions.count() );

	// a click shows the transition
	QSignalSpy spy( page, SIGNAL(transitionDemoRequested(QString,QString,bool)) );
	emit lists[0]->clicked( lists[0]->model()->index( 1, 0 ) );
	QCOMPARE( spy.count(), 1 );
	QCOMPARE( spy.at( 0 ).at( 0 ).toString(), fc->videoTransitions.at( 1 ).identifier );
	QCOMPARE( spy.at( 0 ).at( 2 ).toBool(), true );
}



void TestInterface::transitionDialogShowsTheTransitionWhichIsThere()
{
	AddTransitionDialog dialog( 0, 1 );
	dialog.setCurrent( "Push", "Hard cut", 3.5 );
	QCOMPARE( dialog.videoName(), QString( "Push" ) );
	QCOMPARE( dialog.audioName(), QString( "Hard cut" ) );
	QCOMPARE( dialog.length(), 3.5 * 1000000.0 );
}



// a key made between others must not move the marks to other keys
void TestInterface::newKeyKeepsTheMarksOnTheirKeys()
{
	AnimItem *item = get()->animEditor->animItem;
	Parameter param;
	param.min = 0.0;
	param.max = 1.0;
	param.graph.keys << AnimationKey( AnimationKey::LINEAR, 0, 0 ) << AnimationKey( AnimationKey::LINEAR, 0.4, 0.5 )
		<< AnimationKey( AnimationKey::LINEAR, 0.7, 0.5 ) << AnimationKey( AnimationKey::LINEAR, 1, 1 );
	item->currentParam = &param;
	KeyItem a( item ), b( item ), c( item ), d( item );
	item->keys << &a << &b << &c << &d;
	// the keys 2 and 3 are marked, a new one comes at 0.2, as the index 1
	item->setMarks( QSet<int>() << 2 << 3 );
	int index = item->createKeyAt( 0.2 );
	QCOMPARE( index, 1 );
	QCOMPARE( param.graph.keys.count(), 5 );
	// the marks are on the same keys: they are the 3 and the 4 now
	QCOMPARE( item->marked, QSet<int>() << 3 << 4 );
	QCOMPARE( param.graph.keys[3].x, 0.7 );
	QCOMPARE( param.graph.keys[4].x, 1.0 );
	// one made after the marked ones changes nothing
	item->setMarks( QSet<int>() << 1 );
	item->createKeyAt( 0.85 );
	QCOMPARE( item->marked, QSet<int>() << 1 );

	foreach ( KeyItem *k, item->keys ) {
		if ( k != &a && k != &b && k != &c && k != &d )
			delete k;
	}
	item->keys.clear();
	a.setParentItem( NULL );
	b.setParentItem( NULL );
	c.setParentItem( NULL );
	d.setParentItem( NULL );
	item->clearMarks();
	item->currentParam = NULL;
}



// keys closer than two pixels leave no room to move the one between them: they stay in order
void TestInterface::keyBetweenCloseKeysDoesNotBreakTheOrder()
{
	AnimItem *item = get()->animEditor->animItem;
	Parameter param;
	param.min = 0.0;
	param.max = 1.0;
	// the key at 0.50001 has neighbors at 0.5 and 0.50002: no room for it between them
	param.graph.keys << AnimationKey( AnimationKey::LINEAR, 0, 0 ) << AnimationKey( AnimationKey::LINEAR, 0.5, 0.5 )
		<< AnimationKey( AnimationKey::LINEAR, 0.50001, 0.5 ) << AnimationKey( AnimationKey::LINEAR, 0.50002, 0.5 )
		<< AnimationKey( AnimationKey::LINEAR, 1, 1 );
	item->currentParam = &param;
	KeyItem a( item ), b( item ), c( item ), d( item ), e( item );
	item->keys << &a << &b << &c << &d << &e;
	double w = item->plotWidth();
	item->itemMove( &c, QPointF( w * 0.5 + 40, 20 ), QPointF( w * 0.5, 20 ), QPointF( w * 0.5, 20 ) );
	for ( int i = 1; i < param.graph.keys.count(); ++i )
		QVERIFY2( param.graph.keys[i].x >= param.graph.keys[i - 1].x, qPrintable( QString::number( i ) ) );
	// it stayed where it was
	QCOMPARE( param.graph.keys[2].x, 0.50001 );

	item->keys.clear();
	a.setParentItem( NULL );
	b.setParentItem( NULL );
	c.setParentItem( NULL );
	d.setParentItem( NULL );
	e.setParentItem( NULL );
	item->clearMarks();
	item->currentParam = NULL;
}



// a key which is deleted while it is held: the drag is over, no pointer to it stays
void TestInterface::deletingTheKeyWhichIsHeldEndsTheDrag()
{
	AnimItem *item = get()->animEditor->animItem;
	Parameter param;
	param.min = 0.0;
	param.max = 1.0;
	param.graph.keys << AnimationKey( AnimationKey::LINEAR, 0, 0 ) << AnimationKey( AnimationKey::LINEAR, 0.4, 0.5 )
		<< AnimationKey( AnimationKey::LINEAR, 1, 1 );
	item->currentParam = &param;
	item->keys << new KeyItem( item ) << new KeyItem( item ) << new KeyItem( item );
	item->draggedKey = item->keys[1];
	item->draggingKey = true;
	item->removeKey( 1 );
	QVERIFY( !item->draggingKey );
	QVERIFY( !item->draggedKey );
	QCOMPARE( item->keys.count(), 2 );
	// and the keys built again
	item->draggedKey = item->keys[0];
	item->draggingKey = true;
	item->buildKeys();
	QVERIFY( !item->draggingKey );
	QVERIFY( !item->draggedKey );

	while ( !item->keys.isEmpty() )
		delete item->keys.takeFirst();
	item->clearMarks();
	item->currentParam = NULL;
}



// full scale reads 0 dB, at the right frequency, with nothing elsewhere
void TestInterface::spectrumReadsASine()
{
	const int bin = 85;
	const double rate = 48000;
	QVector<float> sine( SpectrumView::SIZE );
	for ( int i = 0; i < SpectrumView::SIZE; ++i )
		sine[i] = 0.5f * sin( 2 * M_PI * bin * i / SpectrumView::SIZE );
	QVector<float> levels = SpectrumView::spectrum( sine.constData() );
	QCOMPARE( levels.size(), (int)SpectrumView::SIZE / 2 );
	int top = 0;
	for ( int k = 1; k < levels.size(); ++k ) {
		if ( levels[k] > levels[top] )
			top = k;
	}
	QCOMPARE( top, bin );
	// 996 Hz, at -6 dBFS
	QVERIFY2( qAbs( levels[bin] + 6.02f ) < 0.3f, qPrintable( QString::number( levels[bin] ) ) );
	Q_UNUSED( rate );
	for ( int k = 0; k < levels.size(); ++k ) {
		if ( qAbs( k - bin ) > 10 )
			QVERIFY2( levels[k] < -60.0f, qPrintable( QString( "%1: %2" ).arg( k ).arg( levels[k] ) ) );
	}
	// silence is at the bottom
	QVector<float> none( SpectrumView::SIZE, 0.0f );
	QVERIFY( SpectrumView::spectrum( none.constData() )[bin] <= -89.0f );
}



// the meter keeps the last samples, the two channels in one
void TestInterface::meterKeepsTheLastSamples()
{
	AudioMeter meter;
	float out[16];
	int rate = 0;
	quint32 serial = 0;
	QCOMPARE( meter.lastSamples( out, 16, &rate, &serial ), 0 );

	// 10 stereo samples: left i, right -i
	QVector<float> stereo( 20 );
	for ( int i = 0; i < 10; ++i ) {
		stereo[i * 2] = i * 0.01f;
		stereo[i * 2 + 1] = i * 0.03f;
	}
	meter.process( stereo.constData(), 10, 2, 44100 );
	quint32 first = 0;
	meter.lastSamples( out, 16, &rate, &first );
	QCOMPARE( meter.lastSamples( out, 16, &rate, &serial ), 10 );
	QCOMPARE( rate, 44100 );
	QCOMPARE( serial, first );
	for ( int i = 0; i < 10; ++i )
		QVERIFY( qAbs( out[i] - i * 0.02f ) < 1e-6f );
	// the last four only, still older first
	QCOMPARE( meter.lastSamples( out, 4, &rate, &serial ), 4 );
	QVERIFY( qAbs( out[0] - 6 * 0.02f ) < 1e-6f && qAbs( out[3] - 9 * 0.02f ) < 1e-6f );

	// more than it keeps: the end of it, in order
	QVector<float> mono( AudioMeter::KEPT + 100 );
	for ( int i = 0; i < mono.size(); ++i )
		mono[i] = (i % 1000) * 1e-4f;
	meter.process( mono.constData(), mono.size(), 1, 48000 );
	QVector<float> kept( AudioMeter::KEPT );
	QCOMPARE( meter.lastSamples( kept.data(), kept.size(), &rate, &serial ), (int)AudioMeter::KEPT );
	QVERIFY( serial != first );
	for ( int i = 0; i < kept.size(); ++i )
		QVERIFY( qAbs( kept[i] - mono[mono.size() - kept.size() + i] ) < 1e-7f );
	// a new start: nothing is left
	meter.reset();
	QCOMPARE( meter.lastSamples( out, 16, &rate, &serial ), 0 );
}



// the spectrum is one more scope of the panel, and follows the sound that is played
void TestInterface::spectrumIsInTheScopePanel()
{
	AudioMeter meter;
	ScopePanel *panel = new ScopePanel( get()->vw, &meter );
	panel->setTypes( QList<int>() << ScopePanel::SPECTRUM << ScopeView::WAVEFORM );
	QCOMPARE( panel->types(), QList<int>() << ScopeView::WAVEFORM << ScopePanel::SPECTRUM );
	QVERIFY( panel->spectrum->isVisibleTo( panel ) );
	panel->setTypes( QList<int>() << ScopePanel::SPECTRUM );
	QCOMPARE( panel->types(), QList<int>() << ScopePanel::SPECTRUM );
	QVERIFY( !panel->views[ScopeView::HISTOGRAM]->isVisibleTo( panel ) );
	// one is always shown, the spectrum may be the one
	panel->checks[ScopePanel::SPECTRUM]->setChecked( false );
	QCOMPARE( panel->types(), QList<int>() << ScopePanel::SPECTRUM );

	// a second of 1 kHz at full scale, as the audio output feeds it
	QVector<float> samples( 48000 * 2 );
	for ( int i = 0; i < 48000; ++i )
		samples[i * 2] = samples[i * 2 + 1] = sin( 2 * M_PI * 996.09375 * i / 48000 );
	meter.process( samples.constData(), 48000, 2, 48000 );
	QMetaObject::invokeMethod( panel->spectrum, "refresh" );
	QCOMPARE( panel->spectrum->shown[85] > -1.0f, true );
	QVERIFY( panel->spectrum->shown[400] < -60.0f );

	// nothing more is played: it falls, to the bottom
	QTest::qWait( 400 );
	for ( int i = 0; i < 40; ++i ) {
		QTest::qWait( 40 );
		QMetaObject::invokeMethod( panel->spectrum, "refresh" );
	}
	QVERIFY2( panel->spectrum->shown[85] < -80.0f, qPrintable( QString::number( panel->spectrum->shown[85] ) ) );
	delete panel;
}



// the lights above the bars tell that the peaks reached the limit, until the meter is clicked
void TestInterface::vuMeterLightsStayOnUntilClicked()
{
	AudioMeter meter;
	VuMeter vu( &meter );
	vu.resize( 64, 300 );
	vu.show();
	// a second of sound, the left channel at -6 dBFS and the right one at the limit
	QVector<float> samples( 48000 * 2 );
	for ( int i = 0; i < 48000; ++i ) {
		samples[i * 2] = 0.5f;
		samples[i * 2 + 1] = 0.99f;
	}
	meter.process( samples.constData(), 48000, 2, 48000 );
	QMetaObject::invokeMethod( &vu, "refresh" );
	// the lights are above the bars, at x 5 and 20
	auto light = [&]( int bar ) { return QColor( vu.grab().toImage().pixel( 11 + bar * 15, 17 ) ); };
	QVERIFY( light( 1 ).red() > 200 );
	QVERIFY( light( 0 ).red() < 100 );
	// still on when the sound has stopped
	QMetaObject::invokeMethod( &vu, "refresh" );
	QVERIFY( light( 1 ).red() > 200 );
	QTest::mouseClick( &vu, Qt::LeftButton );
	QVERIFY( light( 1 ).red() < 100 );
	// and on again at the next peak
	meter.process( samples.constData(), 48000, 2, 48000 );
	QMetaObject::invokeMethod( &vu, "refresh" );
	QVERIFY( light( 1 ).red() > 200 );
}



// ice to fire or natural colors, from the menu of the player, and kept
void TestInterface::vuMeterColorsCanBeChosen()
{
	VuMeter *vu = get()->findChild<VuMeter*>();
	QVERIFY( vu );
	vu->resize( 64, 300 );
	AudioMeter meter;
	VuMeter alone( &meter );
	alone.resize( 64, 300 );
	alone.show();
	QVector<float> samples( 48000 * 2, 0.5f );
	meter.process( samples.constData(), 48000, 2, 48000 );
	QMetaObject::invokeMethod( &alone, "refresh" );
	// the lowest segment: blue in the ice, green in the natural colors
	auto bottom = [&]() { return QColor( alone.grab().toImage().pixel( 11, 255 ) ); };
	QCOMPARE( alone.palette(), int( VuMeter::ICEFIRE ) );
	QVERIFY( bottom().blue() > bottom().green() );
	alone.setPalette( VuMeter::NATURAL );
	QVERIFY( bottom().green() > bottom().blue() );
	// copper: more red than blue
	alone.setPalette( VuMeter::AMBER );
	QVERIFY( bottom().red() > bottom().blue() + 50 && bottom().red() > bottom().green() );
	alone.setPalette( 99 );
	QCOMPARE( alone.palette(), int( VuMeter::PALETTES ) - 1 );

	// the choice of the menu goes to the meter of the window
	QAction *natural = NULL;
	foreach ( QAction *a, get()->findChildren<QAction*>() ) {
		if ( a->text() == QObject::tr( "Natural" ) && a->isCheckable() )
			natural = a;
	}
	QVERIFY( natural );
	QCOMPARE( vu->palette(), int( VuMeter::ICEFIRE ) );
	natural->trigger();
	QCOMPARE( vu->palette(), int( VuMeter::NATURAL ) );
	QVERIFY( natural->isChecked() );
	// back to the default for the next ones
	foreach ( QAction *a, get()->findChildren<QAction*>() ) {
		if ( a->text() == QObject::tr( "Ice to fire" ) )
			a->trigger();
	}
	QCOMPARE( vu->palette(), int( VuMeter::ICEFIRE ) );
	foreach ( QAction *a, get()->findChildren<QAction*>() ) {
		if ( a->text() == QObject::tr( "Amber" ) && a->isCheckable() )
			a->trigger();
	}
	QCOMPARE( vu->palette(), int( VuMeter::AMBER ) );
	foreach ( QAction *a, get()->findChildren<QAction*>() ) {
		if ( a->text() == QObject::tr( "Ice to fire" ) )
			a->trigger();
	}
	QCOMPARE( vu->palette(), int( VuMeter::ICEFIRE ) );
}

// the shape is moved, stretched on its sides and corners, with the mouse on the video, whatever its turn
void TestInterface::shapeHandlesOnTheVideo()
{
	const int W = 1280, H = 720;
	VideoWidget video;
	video.resize( 640, 360 );
	video.right = 1;
	video.playing = false;
	QSharedPointer<GLFilter> shape = FilterCollection::getGlobalInstance()->createVideoFilter( "GLShape" ).staticCast<GLFilter>();
	shape->setLength( SECONDS );
	shape->enableOVD( true );
	set( *shape, "shape", 0 );
	set( *shape, "width", 25.0 );
	set( *shape, "height", 40.0 );
	set( *shape, "xOffset", 0.0 );
	set( *shape, "yOffset", 0.0 );
	Profile profile;
	Frame *frame = new Frame( NULL ), *input = new Frame( NULL );
	frame->glWidth = W;
	frame->glHeight = H;
	frame->glSAR = 1;
	frame->sample = new ProjectSample();
	FrameSample *frameSample = new FrameSample();
	frame->sample->frames.append( frameSample );
	frameSample->frame = input;
	frameSample->videoFilters.append( shape );
	video.lastFrame = frame;
	QList<Effect*> effects = shape->getMovitEffects();

	auto draw = [&]() {
		input->glWidth = W;
		input->glHeight = H;
		input->glSAR = 1;
		input->glOVD = 0;
		input->glOVDTransformList.clear();
		input->editing = true;
		shape->process( effects, 0, input, &profile );
		QImage image( 640, 360, QImage::Format_RGB32 );
		image.fill( QColor( 120, 160, 90 ) );
		QPainter painter( &image );
		video.drawOVD( &painter, false );
		return image;
	};
	auto mouse = [&]( QEvent::Type type, QPointF at, Qt::KeyboardModifiers modifiers ) {
		QMouseEvent event( type, at, at, type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
			type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, modifiers );
		if ( type == QEvent::MouseButtonPress )
			video.mousePressEvent( &event );
		else if ( type == QEvent::MouseMove )
			video.mouseMoveEvent( &event );
		else
			video.mouseReleaseEvent( &event );
	};
	QObject::connect( &video, &VideoWidget::ovdUpdateSignal, []( QList<OVDUpdateMessage> messages ) {
		for ( auto &m : messages )
			m.filter->ovdUpdate( m.messageType, m.values );
	} );
	auto drag = [&]( QPointF from, QPointF to, Qt::KeyboardModifiers modifiers = Qt::NoModifier ) {
		draw();
		mouse( QEvent::MouseMove, from, modifiers );
		mouse( QEvent::MouseButtonPress, from, modifiers );
		for ( int i = 1; i <= 5; ++i ) {
			mouse( QEvent::MouseMove, from + (to - from) * i / 5.0, modifiers );
			draw();
		}
		mouse( QEvent::MouseButtonRelease, to, modifiers );
		draw();
	};
	auto value = [&]( const char *id ) { return param( *shape, id )->value.toDouble(); };

	// widget pixels are half image pixels: the shape is 160 x 144 in the middle, from 240 to 400 and from 108 to 252
	// the right side goes 80 further: the width grows by 160 pixels, and the left side stays
	drag( QPointF( 400, 180 ), QPointF( 480, 180 ) );
	QVERIFY2( qAbs( value( "width" ) - 37.5 ) < 0.3, qPrintable( QString::number( value( "width" ) ) ) );
	QVERIFY( qAbs( value( "height" ) - 40.0 ) < 0.01 );
	QVERIFY( qAbs( value( "xOffset" ) - 6.25 ) < 0.3 );
	QVERIFY( qAbs( value( "yOffset" ) ) < 0.01 );
	// a corner: the opposite one stays
	drag( QPointF( 240, 108 ), QPointF( 280, 128 ) );
	QVERIFY( qAbs( value( "width" ) - 31.25 ) < 0.3 );
	QVERIFY( qAbs( value( "height" ) - 248.0 * 100 / 720 ) < 0.3 );
	// inside: it moves, with its size
	double width = value( "width" ), height = value( "height" ), x = value( "xOffset" ), y = value( "yOffset" );
	drag( QPointF( 400, 200 ), QPointF( 300, 150 ) );
	QVERIFY( qAbs( value( "width" ) - width ) < 0.01 && qAbs( value( "height" ) - height ) < 0.01 );
	QVERIFY( qAbs( value( "xOffset" ) - ( x - 200.0 * 100 / W ) ) < 0.3 );
	QVERIFY( qAbs( value( "yOffset" ) - ( y - 100.0 * 100 / H ) ) < 0.3 );
	// turned a quarter, a side still changes the size it has before the turn: the width is along the long side
	set( *shape, "rotation", 90.0 );
	set( *shape, "xOffset", 0.0 );
	set( *shape, "yOffset", 0.0 );
	set( *shape, "width", 25.0 );
	set( *shape, "height", 40.0 );
	// 160 high and 144 wide on the screen: its top side is at 180 - 80, the width of the shape is now vertical
	drag( QPointF( 320, 100 ), QPointF( 320, 60 ) );
	QVERIFY2( qAbs( value( "width" ) - 31.25 ) < 0.5, qPrintable( QString::number( value( "width" ) ) ) );
	QVERIFY( qAbs( value( "height" ) - 40.0 ) < 0.01 );

	// the pointer of a bubble has its own handle, away from the box
	set( *shape, "rotation", 0.0 );
	set( *shape, "width", 25.0 );
	set( *shape, "height", 40.0 );
	set( *shape, "xOffset", 0.0 );
	set( *shape, "yOffset", 0.0 );
	set( *shape, "shape", 7 );
	set( *shape, "tipX", 0.0 );
	set( *shape, "tipY", 100.0 );
	// 320 by 288 pixels of the picture: the pointer is 288 under the center, which is 144 pixels of the widget
	drag( QPointF( 320, 324 ), QPointF( 400, 300 ) );
	QVERIFY2( qAbs( value( "tipX" ) - 50.0 ) < 0.5, qPrintable( QString::number( value( "tipX" ) ) ) );
	QVERIFY2( qAbs( value( "tipY" ) - 240.0 * 100 / 288 ) < 0.5, qPrintable( QString::number( value( "tipY" ) ) ) );
	// the box did not move or change
	QVERIFY( qAbs( value( "width" ) - 25.0 ) < 0.01 && qAbs( value( "height" ) - 40.0 ) < 0.01 );
	QVERIFY( qAbs( value( "xOffset" ) ) < 0.01 && qAbs( value( "yOffset" ) ) < 0.01 );
	video.lastFrame = NULL;
}

