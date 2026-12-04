#include "testwindow.h"

#include <QTranslator>

#include "testapplication.h"



void TestApplication::opensTheMainWindow()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL display" );
	TopWindow *window = TestWindow::get();
	QVERIFY( window->timeline && window->sampler && window->sourcePage && window->animEditor && window->hintBar );
	QVERIFY( !window->isProjectModified() );
	QApplication::processEvents( QEventLoop::ExcludeUserInputEvents );
	QCOMPARE( TestWindow::unexpectedWindows().join( ", " ), QString() );
}



void TestApplication::loadsTheTranslations()
{
	foreach ( const QString &language, QStringList() << "fr" << "es" ) {
		QTranslator translator;
		QVERIFY2( translator.load( ":/translations/machintruc_" + language ), qPrintable( language ) );
		QVERIFY( !translator.translate( "MainWindow", "&Save" ).isEmpty() );
	}
}
