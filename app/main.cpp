#ifndef Q_OS_UNIX
#include <SDL.h>
#endif

#include <QApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <QStyleFactory>

#include "DarkStyle.h"
#include "gui/topwindow.h"
#include "gui/wheelguard.h"
#include "gui/focusguard.h"

// after the headers of the program: epoxy, which they bring in, must come before the GL ones of Qt
#include <QOpenGLContext>
#include <QOffscreenSurface>
#include <QMessageBox>
#include <QOpenGLContext>


// Nothing can be shown without OpenGL, and the video widget would crash trying.
static bool openGLWorks()
{
	QOpenGLContext context;
	if ( !context.create() )
		return false;
	QOffscreenSurface surface;
	surface.setFormat( context.format() );
	surface.create();
	if ( !surface.isValid() )
		return false;
	bool works = context.makeCurrent( &surface ) && QOpenGLContext::currentContext() != NULL;
	context.doneCurrent();
	return works;
}


#ifdef Q_OS_UNIX
int main(int argc, char **argv)
#else
int SDL_main(int argc, char **argv)
#endif
{
#ifdef Q_OS_UNIX
	QCoreApplication::setAttribute( Qt::AA_X11InitThreads );
	QCoreApplication::setAttribute( Qt::AA_DontUseNativeDialogs );
#endif

#ifdef Q_OS_LINUX
	// The video widget doesn't render properly on native Wayland, so use X11 (XWayland).
	// Setting QT_QPA_PLATFORM in the environment still overrides this.
	if ( qEnvironmentVariableIsEmpty( "QT_QPA_PLATFORM" ) )
		qputenv( "QT_QPA_PLATFORM", "xcb" );
#endif

	// the contexts of the video widget and of the engine see each other's textures
	QCoreApplication::setAttribute( Qt::AA_ShareOpenGLContexts );

	QApplication app(argc, argv);
	//qDebug() << QStyleFactory::keys();
	app.setStyle(new DarkStyle);
	app.installEventFilter( new WheelGuard( &app ) );
	app.installEventFilter( new FocusGuard( &app ) );

	// Follows the language of the system, LANGUAGE=en gets the original texts.
	// Translators must be installed before anything calls tr().
	QTranslator qtTranslator, translator;
	if ( qtTranslator.load( QLocale(), "qtbase", "_", QLibraryInfo::location( QLibraryInfo::TranslationsPath ) ) )
		app.installTranslator( &qtTranslator );
	if ( translator.load( QLocale(), "machintruc", "_", ":/translations" ) )
		app.installTranslator( &translator );
	
	if ( !openGLWorks() ) {
		QString message = QCoreApplication::translate( "main", "OpenGL could not be initialized, MachinTruc cannot run.\n\n"
			"Check the driver of your graphics card. After an update of the driver, restart the computer." );
		qCritical( "%s", qPrintable( message ) );
		QMessageBox::critical( NULL, "MachinTruc", message );
		return 1;
	}

	srand((unsigned)time(0));

	TopWindow *tw = new TopWindow();
	tw->show();

	return app.exec();
}
