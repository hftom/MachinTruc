// movit and epoxy before any Qt OpenGL header
#include <epoxy/gl.h>

#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QTimer>
#include <QTranslator>

#include "gui/topwindow.h"
#include "gui/mimetypes.h"
#include "DarkStyle.h"

#include "testapplication.h"



namespace {

// the clips of a track
int clips( Sampler *sampler, int track )
{
	return sampler->getCurrentScene()->tracks.at( track )->clipCount();
}

// a message box would wait for an answer for ever
class NoDialog : public QTimer
{
public:
	NoDialog() {
		connect( this, &QTimer::timeout, [this](){
			if ( QDialog *dialog = qobject_cast<QDialog*>( QApplication::activeModalWidget() ) ) {
				++count;
				dialog->reject();
			}
		} );
		start( 50 );
	}
	int count = 0;
};

}



void TestApplication::initTestCase()
{
	window = NULL;
	QOffscreenSurface surface;
	surface.create();
	QOpenGLContext context;
	ready = QGuiApplication::platformName() == "xcb" && context.create() && context.makeCurrent( &surface );
	if ( ready )
		context.doneCurrent();
}



void TestApplication::init()
{
	if ( !ready )
		QSKIP( "no OpenGL display" );
}



void TestApplication::opensTheMainWindow()
{
	QApplication::setStyle( new DarkStyle );
	NoDialog dialogs;
	// never deleted: the application only ends with its threads running
	window = new TopWindow();
	QVERIFY( window->timeline && window->sampler && window->sourcePage && window->animEditor && window->hintBar );
	QVERIFY( !window->isProjectModified() );
	QApplication::processEvents( QEventLoop::ExcludeUserInputEvents );
	QCOMPARE( dialogs.count, 0 );
}



void TestApplication::savesAndReopensAProject()
{
	QVERIFY( window );
	NoDialog dialogs;
	// a title needs no media file
	window->sourcePage->addBuiltin( "GLSL_Blank", QPixmap() );
	double start, length;
	int title;
	Source *source = window->getDroppedCut( 0, MIMETYPESOURCE, "TITLE", start, length, title );
	QVERIFY( source );
	Scene *scene = window->sampler->getCurrentScene();
	Clip *clip = scene->createClip( source, 0, start, length );
	window->timeline->addTitle( clip, title );
	scene->addClip( clip, 0 );
	QVERIFY( window->isProjectModified() );

	QString file = QDir::currentPath() + "/application.mct";
	QVERIFY( window->writeProject( file ) );
	QVERIFY( !window->isProjectModified() );

	window->newProject();
	QCOMPARE( clips( window->sampler, 0 ), 0 );

	QString backup;
	window->loadingBackup = false;
	QVERIFY( window->loadProject( file, backup ) );
	window->currentProjectFile = file;
	QCOMPARE( clips( window->sampler, 0 ), 1 );
	QVERIFY( !window->isProjectModified() );
	QCOMPARE( dialogs.count, 0 );
}



void TestApplication::deletesAndUndoes()
{
	QVERIFY( window );
	window->timeline->selectAll();
	window->timeline->deleteClips( false, false );
	QCOMPARE( clips( window->sampler, 0 ), 0 );
	QVERIFY( window->isProjectModified() );
	window->undoStack.undo();
	QCOMPARE( clips( window->sampler, 0 ), 1 );
	QVERIFY( !window->isProjectModified() );
	window->undoStack.redo();
	QCOMPARE( clips( window->sampler, 0 ), 0 );
	window->undoStack.undo();
}



void TestApplication::loadsTheTranslations()
{
	foreach ( const QString &language, QStringList() << "fr" << "es" ) {
		QTranslator translator;
		QVERIFY2( translator.load( ":/translations/machintruc_" + language ), qPrintable( language ) );
		QVERIFY( !translator.translate( "MainWindow", "&Save" ).isEmpty() );
	}
}
