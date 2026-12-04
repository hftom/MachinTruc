#include "testwindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QGraphicsSceneDragDropEvent>
#include <QListWidget>
#include <QMouseEvent>
#include <QPushButton>

#include "gui/profiledialog.h"
#include "gui/projectclipspage.h"
#include "videoout/videowidget.h"

#include "testsources.h"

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
	int title;
	QCOMPARE( w->getDroppedCut( 0, MIMETYPESOURCE, source->getFileName(), start, length, title ), source );
	QCOMPARE( start, source->getProfile().getStreamStartTime() + 50 * frame );
	QCOMPARE( length, 100 * frame );

	w->switchButton->setChecked( true );
	QVERIFY( !w->inButton->isEnabled() && w->seekSlider->markStart < 0 );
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
	QVERIFY( !w->inButton->isEnabled() && w->seekSlider->markStart < 0 );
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
	w->undoStack.clear();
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
	int title;
	Source *blank = w->getDroppedCut( 0, MIMETYPESOURCE, "TITLE", start, length, title );
	QVERIFY( blank );
	Scene *scene = w->sampler->getCurrentScene();
	Clip *clip = scene->createClip( blank, 0, start, length );
	w->timeline->addTitle( clip, title );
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

