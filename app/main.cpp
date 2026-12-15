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
	// QGLWidget doesn't render properly on native Wayland, so use X11 (XWayland).
	// Setting QT_QPA_PLATFORM in the environment still overrides this.
	if ( qEnvironmentVariableIsEmpty( "QT_QPA_PLATFORM" ) )
		qputenv( "QT_QPA_PLATFORM", "xcb" );
#endif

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
	
	srand((unsigned)time(0));

	TopWindow *tw = new TopWindow();
	tw->show();

	return app.exec();
}
