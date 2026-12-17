#include "testwindow.h"

#include <QApplication>
#include <QStatusBar>

#include "testtimelines.h"

using namespace TestWindow;



namespace {

Sampler* sampler() { return get()->sampler; }
int shown() { return sampler()->timelineIndex(); }
int count() { return sampler()->getSceneList().count(); }
void undo() { get()->undoGroup.activeStack()->undo(); }
QString layoutOf( int scene, int track )
{
	QStringList list;
	Track *t = sampler()->getSceneList().at( scene )->tracks.at( track );
	for ( int i = 0; i < t->clipCount(); ++i )
		list << QString::number( t->clipAt( i )->position() / SECONDS ) + "+" + QString::number( t->clipAt( i )->length() / SECONDS );
	return list.join( " " );
}

}



void TestTimelines::cleanup()
{
	if ( available() )
		QCOMPARE( unexpectedWindows().join( ", " ), QString() );
}



void TestTimelines::init()
{
	if ( !available() )
		QSKIP( "no OpenGL display" );
	reset();
}



void TestTimelines::newTimelineIsEmptyAndShown()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	QCOMPARE( count(), 1 );
	QVERIFY( w->timelineTabs->isHidden() );

	w->newTimeline();
	QCOMPARE( count(), 2 );
	QCOMPARE( shown(), 1 );
	QCOMPARE( layout( 0 ), QString() );
	QVERIFY( viewsAgree() );
	QVERIFY( !w->timelineTabs->isHidden() );
	QCOMPARE( w->timelineTabs->count(), 2 );
	QCOMPARE( w->timelineTabs->currentIndex(), 1 );
	QCOMPARE( sampler()->getCurrentScene()->tracks.count(), 3 );
}



void TestTimelines::eachTimelineKeepsItsClips()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	addClip( source, 1, 5, 20 );
	QString first0 = layout( 0 ), first1 = layout( 1 );
	w->timeline->moveCursor( 4 * SECONDS );

	w->newTimeline();
	addClip( source, 0, 30, 7 );
	QCOMPARE( layout( 0 ), QString( "30+7(0)" ) );
	QVERIFY( viewsAgree() );

	// back to the first, at the place where it was left
	w->switchTimeline( 0 );
	QCOMPARE( shown(), 0 );
	QCOMPARE( layout( 0 ), first0 );
	QCOMPARE( layout( 1 ), first1 );
	QVERIFY( viewsAgree() );
	QCOMPARE( sampler()->timelinePTS(), 4 * SECONDS );
	QCOMPARE( w->timeline->playheadFrame(), 4 * SECONDS );

	w->switchTimeline( 1 );
	QCOMPARE( layout( 0 ), QString( "30+7(0)" ) );
	QCOMPARE( layout( 1 ), QString() );
	QVERIFY( viewsAgree() );
	// what is left holds no decoder
	foreach ( Track *t, sampler()->getSceneList().at( 0 )->tracks ) {
		for ( int i = 0; i < t->clipCount(); ++i )
			QVERIFY( !sampler()->playerOf( sampler()->getSceneList().at( 0 ) )->input( t->clipAt( i ) ) );
	}
}



void TestTimelines::undoStaysInItsTimeline()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	Clip *a = addClip( source, 0, 0, 10 );
	QString before = layout( 0 );
	drag( a, 0, 15 );
	QString moved = layout( 0 );
	QVERIFY( moved != before );

	w->newTimeline();
	addClip( source, 0, 0, 5 );
	// the move of the clip of the other timeline is not to be undone here
	int index = w->undoGroup.activeStack()->index();
	undo();
	undo();
	undo();
	QCOMPARE( layoutOf( 1, 0 ), QString( "0+5" ) );
	QCOMPARE( layoutOf( 0, 0 ), QString( "15+10" ) );
	Q_UNUSED( index );

	w->switchTimeline( 0 );
	QVERIFY( w->undoGroup.activeStack()->canUndo() );
	undo();
	QCOMPARE( layout( 0 ), before );
	QVERIFY( viewsAgree() );
	// and the other one was not touched
}



void TestTimelines::duplicateIsIndependent()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	addClip( source, 0, 12, 5 );
	addClip( source, 1, 3, 8 );
	QString first0 = layout( 0 ), first1 = layout( 1 );
	sampler()->getCurrentScene()->setName( "Long" );

	w->duplicateTimeline();
	QCOMPARE( count(), 2 );
	QCOMPARE( shown(), 1 );
	QCOMPARE( layout( 0 ), first0 );
	QCOMPARE( layout( 1 ), first1 );
	QVERIFY( viewsAgree() );
	QVERIFY( sampler()->getCurrentScene()->name() != "Long" );
	QVERIFY( sampler()->getCurrentScene()->name().contains( "Long" ) );

	// deleting a clip of the copy leaves the original
	select( sampler()->getCurrentScene()->tracks[0]->clipAt( 0 ) );
	pressDelete();
	QVERIFY( layout( 0 ) != first0 );
	QCOMPARE( layoutOf( 0, 0 ), QString( "0+10 12+5" ) );
	w->switchTimeline( 0 );
	QCOMPARE( layout( 0 ), first0 );
	QVERIFY( viewsAgree() );
}



void TestTimelines::deleteTheShownOne()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	QString first = layout( 0 );
	w->newTimeline();
	w->newTimeline();
	QCOMPARE( count(), 3 );
	QCOMPARE( shown(), 2 );

	// empty ones are deleted without a question
	w->deleteTimeline();
	QCOMPARE( count(), 2 );
	QCOMPARE( shown(), 1 );
	w->deleteTimeline( 0 + 1 );
	QCOMPARE( count(), 1 );
	QCOMPARE( shown(), 0 );
	QCOMPARE( layout( 0 ), first );
	QVERIFY( viewsAgree() );
	QVERIFY( w->timelineTabs->isHidden() );
	// the last one stays
	w->deleteTimeline();
	QCOMPARE( count(), 1 );
	// the stacks of the ones deleted are gone
	QCOMPARE( w->undoStacks.count(), 1 );
}



void TestTimelines::savedAndReadBack()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	sampler()->getCurrentScene()->setName( QString::fromUtf8( "Version longue" ) );
	w->newTimeline();
	addClip( source, 1, 6, 4 );
	addClip( source, 0, 2, 3 );
	QVERIFY( w->isProjectModified() );

	QString file = QDir::currentPath() + "/timelines.mct";
	QVERIFY( w->writeProject( file ) );
	w->savedState = w->projectState();
	reset();
	QCOMPARE( count(), 1 );
	QVERIFY( load( file ) );
	QCOMPARE( count(), 2 );
	QVERIFY( !w->isProjectModified() );
	QCOMPARE( sampler()->getSceneList().at( 0 )->name(), QString::fromUtf8( "Version longue" ) );
	QCOMPARE( sampler()->getSceneList().at( 1 )->name(), QString() );
	QCOMPARE( layoutOf( 0, 0 ), QString( "0+10" ) );
	QCOMPARE( layoutOf( 1, 0 ), QString( "2+3" ) );
	QCOMPARE( layoutOf( 1, 1 ), QString( "6+4" ) );
	// the first is shown, with its tabs
	QCOMPARE( shown(), 0 );
	QCOMPARE( w->timelineTabs->count(), 2 );
	QCOMPARE( w->timelineTabs->tabText( 0 ), QString::fromUtf8( "Version longue" ) );
	QVERIFY( viewsAgree() );
}



// a project opened while another one is shown: the clips of the first are gone, and the timeline is painted before and after
void TestTimelines::openedOverAnotherProject()
{
	TopWindow *w = get();
	Source *source = addSource( "overone", 100 );
	addClip( source, 0, 0, 10 );
	addClip( source, 0, 12, 5 );
	w->newTimeline();
	addClip( source, 0, 1, 4 );
	QString first = QDir::currentPath() + "/overfirst.mct";
	QVERIFY( w->writeProject( first ) );
	reset();
	source = addSource( "overtwo", 100 );
	addClip( source, 0, 0, 3 );
	addClip( source, 1, 2, 6 );
	QString second = QDir::currentPath() + "/oversecond.mct";
	QVERIFY( w->writeProject( second ) );
	reset();

	QVERIFY( load( first ) );
	QApplication::processEvents();
	w->timeline->views().first()->grab();
	// as the menu does, with the first one still on the screen
	for ( int i = 0; i < 3; ++i ) {
		w->openProjectFile( i % 2 ? first : second );
		QApplication::processEvents();
		w->timeline->views().first()->grab();
		QApplication::sendPostedEvents();
	}
	QVERIFY( viewsAgree() );
}



// the export, and what is played, are the ones of the timeline shown
void TestTimelines::aProjectWithMissingFilesIsMarkedChanged()
{
	TopWindow *w = get();
	Source *source = addSource( "gonelater", 100 );
	addClip( source, 0, 0, 10 );
	QString file = QDir::currentPath() + "/missing.mct";
	QVERIFY( w->writeProject( file ) );
	// the media is no more where the project says it is
	QFile project( file );
	QVERIFY( project.open( QIODevice::ReadWrite ) );
	QByteArray text = project.readAll();
	QVERIFY( text.contains( "gonelater.mp4" ) );
	text.replace( "gonelater.mp4", "disappeared.mp4" );
	project.resize( 0 );
	project.write( text );
	project.close();
	reset();
	unexpectedWindows();
	QVERIFY( load( file ) );
	// the dialog of what was left out was shown, and answered by the harness
	QVERIFY( unexpectedWindows().join( "," ).contains( "QMessageBox" ) );
	QCOMPARE( layoutOf( 0, 0 ), QString() );
	QVERIFY( w->isProjectModified() );
	// one which loads whole is not
	reset();
	source = addSource( "stays", 100 );
	addClip( source, 0, 0, 10 );
	QVERIFY( w->writeProject( file ) );
	reset();
	QVERIFY( load( file ) );
	QVERIFY( !w->isProjectModified() );
}



void TestTimelines::exportsTheShownOne()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	w->newTimeline();
	addClip( source, 0, 0, 3 );
	QCOMPARE( sampler()->currentTimelineSceneDuration(), 3 * SECONDS );
	w->switchTimeline( 0 );
	QCOMPARE( sampler()->currentTimelineSceneDuration(), 10 * SECONDS );
}



void TestTimelines::severalClipsOfATrackAreCopiedToAnother()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	Clip *a = addClip( source, 0, 0, 10 );
	Clip *b = addClip( source, 0, 12, 5 );
	select( a );
	select( b, true );
	w->timeline->editCopy( w->clipboard );

	w->newTimeline();
	w->timeline->moveCursor( 20 * SECONDS );
	w->timeline->editPaste( w->clipboard );
	QCOMPARE( layoutOf( 1, 0 ), QString( "20+10 32+5" ) );
	QVERIFY( viewsAgree() );
}



void TestTimelines::clipsOfSeveralTracksAreCopiedToAnother()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	Clip *a = addClip( source, 0, 0, 10 );
	Clip *b = addClip( source, 1, 4, 5 );
	select( a );
	select( b, true );
	w->timeline->editCopy( w->clipboard );

	w->newTimeline();
	w->timeline->moveCursor( 20 * SECONDS );
	w->timeline->editPaste( w->clipboard );
	QCOMPARE( layoutOf( 1, 0 ), QString( "20+10" ) );
	QCOMPARE( layoutOf( 1, 1 ), QString( "24+5" ) );
	QVERIFY( viewsAgree() );
}



void TestTimelines::refusedPasteIsSaid()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	select( addClip( source, 0, 0, 10 ) );
	select( addClip( source, 2, 4, 5 ), true );
	w->timeline->editCopy( w->clipboard );

	// a timeline with two tracks only
	Scene *small = sampler()->addTimeline();
	QVERIFY( small->removeTrack( 2 ) );
	w->switchTimeline( 1 );
	w->statusBar()->clearMessage();
	w->timeline->editPaste( w->clipboard );
	QCOMPARE( layoutOf( 1, 0 ), QString() );
	QVERIFY( !w->statusBar()->currentMessage().isEmpty() );
	// in the color of the alerts, the usual one again when the message is gone
	QColor usual = Qt::white;
	QVERIFY( w->statusBar()->palette().color( QPalette::WindowText ) != usual );
	w->statusBar()->clearMessage();
	QCOMPARE( w->statusBar()->palette().color( QPalette::WindowText ), usual );

	// and where it fits there is nothing said
	w->switchTimeline( 0 );
	w->statusBar()->clearMessage();
	w->timeline->moveCursor( 30 * SECONDS );
	w->timeline->cursor->setActiveTrack( 2 );
	w->timeline->editPaste( w->clipboard );
	QCOMPARE( layoutOf( 0, 0 ), QString( "0+10 30+10" ) );
	QCOMPARE( layoutOf( 0, 2 ), QString( "4+5 34+5" ) );
	QVERIFY( w->statusBar()->currentMessage().isEmpty() );
}



void TestTimelines::aTimelineIsAClipOfAnother()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	addClip( source, 1, 2, 5 );
	w->newTimeline();
	// the second, with a clip of its own, gets the first as a clip at the playhead
	addClip( source, 1, 30, 4 );
	w->timeline->moveCursor( 12 * SECONDS );
	w->timeline->cursor->setActiveTrack( 0 );
	w->insertTimeline( 0 );
	QCOMPARE( layoutOf( 1, 0 ), QString( "12+10" ) );
	QCOMPARE( layoutOf( 1, 1 ), QString( "30+4" ) );
	QVERIFY( viewsAgree() );
	Clip *nested = sampler()->getCurrentScene()->tracks[0]->clipAt( 0 );
	QCOMPARE( nested->getType(), InputBase::TIMELINE );
	QVERIFY( nested->getSource()->getTimeline() == sampler()->getSceneList().at( 0 ) );
	// the tab gave it a name
	QVERIFY( !sampler()->getSceneList().at( 0 )->name().isEmpty() );
	QCOMPARE( nested->getSource()->getDisplayName(), sampler()->getSceneList().at( 0 )->name() );

	// undone as any clip
	undo();
	QCOMPARE( layoutOf( 1, 0 ), QString() );
	QVERIFY( viewsAgree() );
	get()->undoGroup.activeStack()->redo();
	QCOMPARE( layoutOf( 1, 0 ), QString( "12+10" ) );

	// copied, and pasted in a third timeline
	select( nested );
	w->timeline->editCopy( w->clipboard );
	w->newTimeline();
	w->timeline->moveCursor( 3 * SECONDS );
	w->timeline->editPaste( w->clipboard );
	QCOMPARE( layoutOf( 2, 0 ), QString( "3+10" ) );
	QVERIFY( sampler()->getCurrentScene()->tracks[0]->clipAt( 0 )->getSource()->getTimeline() == sampler()->getSceneList().at( 0 ) );
	QVERIFY( viewsAgree() );
}



// as a file is, it has the length it has: a clip of it can not show more
void TestTimelines::aTimelineIsNotLongerThanItIs()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	w->newTimeline();
	w->timeline->moveCursor( 12 * SECONDS );
	w->timeline->cursor->setActiveTrack( 0 );
	w->insertTimeline( 0 );
	Clip *nested = sampler()->getCurrentScene()->tracks[0]->clipAt( 0 );
	QCOMPARE( layout( 0 ), QString( "12+10(0)" ) );
	// away from the clip: the edges are drawn to the playhead
	w->timeline->moveCursor( 60 * SECONDS );

	// not longer at the end, nor at the start
	drag( nested, 2, 20 );
	QCOMPARE( layout( 0 ), QString( "12+10(0)" ) );
	drag( nested, 1, -5 );
	QCOMPARE( layout( 0 ), QString( "12+10(0)" ) );
	QVERIFY( viewsAgree() );

	// shortened at the start, it shows what follows: the start of what is shown moves
	drag( nested, 1, 3 );
	QCOMPARE( layout( 0 ), QString( "15+7(3)" ) );
	// and given back what was cut, no more (the steps of the mouse are of 0.4 s: the last one inside the limit is kept)
	drag( nested, 1, -3 );
	QCOMPARE( layout( 0 ), QString( "12+10(0)" ) );
	drag( nested, 2, -4 );
	QCOMPARE( layout( 0 ), QString( "12+6(0)" ) );
	drag( nested, 2, 4 );
	QCOMPARE( layout( 0 ), QString( "12+10(0)" ) );
}



void TestTimelines::aTimelineIsNotUsedInsideItself()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	w->newTimeline();
	// itself
	w->statusBar()->clearMessage();
	w->insertTimeline( 1 );
	QCOMPARE( layoutOf( 1, 0 ), QString() );
	QVERIFY( !w->statusBar()->currentMessage().isEmpty() );
	// the first one in the second, then the second in the first
	w->insertTimeline( 0 );
	QCOMPARE( layoutOf( 1, 0 ), QString( "0+10" ) );
	w->switchTimeline( 0 );
	w->statusBar()->clearMessage();
	w->insertTimeline( 1 );
	QCOMPARE( layoutOf( 0, 0 ), QString( "0+10" ) );
	QVERIFY( !w->statusBar()->currentMessage().isEmpty() );
	QCOMPARE( sampler()->getSceneList().at( 0 )->tracks[1]->clipCount(), 0 );
	QVERIFY( sampler()->getSceneList().at( 1 )->shows( sampler()->getSceneList().at( 0 ) ) );
	QVERIFY( !sampler()->getSceneList().at( 0 )->shows( sampler()->getSceneList().at( 1 ) ) );

	// pasting it would do the same
	w->switchTimeline( 1 );
	select( sampler()->getCurrentScene()->tracks[0]->clipAt( 0 ) );
	w->timeline->editCopy( w->clipboard );
	w->switchTimeline( 0 );
	w->statusBar()->clearMessage();
	w->timeline->moveCursor( 20 * SECONDS );
	w->timeline->editPaste( w->clipboard );
	QCOMPARE( layoutOf( 0, 0 ), QString( "0+10" ) );
	QVERIFY( !w->statusBar()->currentMessage().isEmpty() );
}



void TestTimelines::aTimelineUsedElsewhereIsNotDeleted()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	w->newTimeline();
	w->insertTimeline( 0 );
	QCOMPARE( count(), 2 );
	w->statusBar()->clearMessage();
	w->deleteTimeline( 0 );
	QCOMPARE( count(), 2 );
	QVERIFY( !w->statusBar()->currentMessage().isEmpty() );
	QCOMPARE( sampler()->timelinesShowing( sampler()->getSceneList().at( 0 ) ).count(), 1 );
}



void TestTimelines::historyOfAnotherTimelineDoesNotKeepADeletedOne()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	// the second one shows the first as a clip, then takes it away: the removal is in its history
	w->newTimeline();
	w->timeline->moveCursor( 12 * SECONDS );
	w->timeline->cursor->setActiveTrack( 0 );
	w->insertTimeline( 0 );
	QVERIFY( sampler()->getCurrentScene()->tracks[0]->clipCount() == 1 );
	select( sampler()->getCurrentScene()->tracks[0]->clipAt( 0 ) );
	pressDelete();
	QCOMPARE( sampler()->getCurrentScene()->tracks[0]->clipCount(), 0 );
	QUndoStack *stack = get()->undoGroup.activeStack();
	QVERIFY( stack->canUndo() );
	// the first one is not shown by anyone any more: it can be deleted (it is emptied, to not be asked)
	Scene *first = sampler()->getSceneList().at( 0 );
	first->removeClip( first->tracks[0]->clipAt( 0 ) );
	w->deleteTimeline( 0 );
	QCOMPARE( count(), 1 );
	// what could bring the clip back is gone, and so what would be freed
	QVERIFY( !stack->canUndo() );
	QVERIFY( !stack->canRedo() );
	QVERIFY( viewsAgree() );
}



void TestTimelines::nestedTimelinesAreSavedAndReadBack()
{
	TopWindow *w = get();
	Source *source = addSource( "timelines", 100 );
	addClip( source, 0, 0, 10 );
	sampler()->getCurrentScene()->setName( "Titles" );
	w->newTimeline();
	addClip( source, 1, 30, 4 );
	w->timeline->moveCursor( 12 * SECONDS );
	w->timeline->cursor->setActiveTrack( 0 );
	w->insertTimeline( 0 );
	QString id = sampler()->getSceneList().at( 0 )->id();
	QVERIFY( !id.isEmpty() );
	// a speed, which a project written by hand could give, is not kept
	sampler()->getCurrentScene()->tracks[0]->clipAt( 0 )->setSpeed( 3 );

	QString file = QDir::currentPath() + "/nested.mct";
	QVERIFY( w->writeProject( file ) );
	w->savedState = w->projectState();
	reset();
	QVERIFY( load( file ) );
	QCOMPARE( count(), 2 );
	QVERIFY( !w->isProjectModified() );
	QCOMPARE( sampler()->getSceneList().at( 0 )->id(), id );
	QCOMPARE( layoutOf( 1, 0 ), QString( "12+10" ) );
	Clip *nested = sampler()->getSceneList().at( 1 )->tracks[0]->clipAt( 0 );
	QVERIFY( nested->getSource()->getTimeline() == sampler()->getSceneList().at( 0 ) );
	QCOMPARE( nested->getSource()->getDisplayName(), QString( "Titles" ) );
	QCOMPARE( nested->getSpeed(), 1.0 );
	// not in the list of the sources of the project
	QVERIFY( !w->sourcePage->getAllSources( false ).contains( nested->getSource() ) );
	// the one shown is the first, and showing the second draws the clip
	w->switchTimeline( 1 );
	QVERIFY( viewsAgree() );
}
