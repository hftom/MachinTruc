#include <cstdio>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "AutoTest.h"



// usage: tests [-suite Name] [QtTest options]
int main( int argc, char *argv[] )
{
	// nothing must be read from or written to the home of the user, where
	// the application keeps its caches
	QTemporaryDir home;
	if ( !home.isValid() )
		return 1;
	qputenv( "HOME", home.path().toLocal8Bit() );
	foreach ( const char *name, QList<const char*>() << "XDG_CONFIG_HOME" << "XDG_CACHE_HOME" << "XDG_DATA_HOME" )
		qputenv( name, (home.path() + "/" + name).toLocal8Bit() );
	// no sound, and the same display system as the application, if there is one
	qputenv( "SDL_AUDIODRIVER", "dummy" );
	if ( qEnvironmentVariableIsEmpty( "QT_QPA_PLATFORM" ) && !qEnvironmentVariableIsEmpty( "DISPLAY" ) )
		qputenv( "QT_QPA_PLATFORM", "xcb" );
	QCoreApplication::setAttribute( Qt::AA_X11InitThreads );
	QCoreApplication::setAttribute( Qt::AA_DontUseNativeDialogs );
	// the tests write their files here
	QFile::copy( QString( TESTDIR ) + "/test.mp4", home.path() + "/test.mp4" );
	QDir::setCurrent( home.path() );

	QApplication app( argc, argv );

	QStringList args = app.arguments();
	QString only;
	int i = args.indexOf( "-suite" );
	if ( i > 0 && i + 1 < args.count() ) {
		only = args[i + 1];
		args.removeAt( i + 1 );
		args.removeAt( i );
	}

	int failures = 0;
	foreach ( QObject *test, AutoTest::testList() ) {
		if ( only.isEmpty() || test->objectName() == only )
			failures += QTest::qExec( test, args );
	}
	printf( failures ? "FAIL!  : %d test(s) failed\n" : "PASS   : all tests\n", failures );
	return failures ? 1 : 0;
}
