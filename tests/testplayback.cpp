// movit and epoxy before any Qt OpenGL header
#include <epoxy/gl.h>

#include <QGLWidget>
#include <QImage>

#include "testplayback.h"
#include "testwindow.h"
#include "engine/sampler.h"
#include "engine/metronom.h"
#include "input/input_image.h"



namespace {

// A sampler playing a still picture on all the tracks, and the positions, in
// frames, of what it shows. Never deleted: its threads run until the end.
class Player : public QObject
{
public:
	Player() : sampler( new Sampler() ), ok( false ) {
		QGLWidget *root = hiddenWidget( NULL );
		QGLWidget *composer = hiddenWidget( root ), *metronom = hiddenWidget( root );
		sampler->setMetronomContext( metronom );
		ok = composer->isSharing() && sampler->setComposerContext( composer );

		// as the video widget does with what it displays
		auto show = [this]( Frame *f ) {
			shown << qRound( f->pts() / f->profile.getVideoFrameDuration() );
			sampler->getMetronom()->setLastFrame( f );
		};
		connect( sampler->getMetronom(), &Metronom::newFrame, this, show );
		connect( sampler, &Sampler::newFrame, this, show );

		QImage picture( 320, 240, QImage::Format_RGB32 );
		picture.fill( Qt::darkCyan );
		picture.save( "playback.png" );
		InputImage probe;
		Profile profile;
		ok = ok && probe.probe( "playback.png", &profile );
		Source *source = new Source( InputBase::IMAGE, "playback.png", profile );
		sampler->switchMode( true );  // the timeline, not the source preview
		Scene *scene = sampler->getCurrentScene();
		for ( int t = 0; t < scene->tracks.count(); ++t )
			scene->addClip( scene->createClip( source, 0, 0, 60 * SECONDS ), t );
		sampler->slideSeek( 10 * SECONDS );
		waitFrames( 1 );
	}

	void waitFrames( int count ) {
		int wanted = shown.count() + count;
		for ( int i = 0; i < 300 && shown.count() < wanted; ++i )
			QTest::qWait( 10 );
	}

	void play( bool backward ) {
		sampler->play( true, backward );
		waitFrames( 6 );
		sampler->play( false );
		// what the composer queued ahead stays queued
		QTest::qWait( 300 );
	}

	// the positions shown since the last call, still pictures repeated once removed
	QList<int> take() {
		QList<int> list;
		foreach ( int frame, shown ) {
			if ( list.isEmpty() || list.last() != frame )
				list << frame;
		}
		shown.clear();
		return list;
	}

	Sampler *sampler;
	QList<int> shown;
	bool ok;

private:
	// a resize would make current here a context given to a thread of the engine
	bool eventFilter( QObject*, QEvent *event ) {
		return event->type() == QEvent::Resize;
	}

	QGLWidget* hiddenWidget( QGLWidget *shared ) {
		QGLWidget *w = new QGLWidget( NULL, shared );
		w->setAttribute( Qt::WA_DontShowOnScreen );
		w->installEventFilter( this );
		w->makeCurrent();
		w->doneCurrent();
		return w;
	}
};

Player* player()
{
	static Player *p = new Player();
	return p;
}

// whether each frame follows the previous one
bool follows( int last, const QList<int> &frames, bool backward )
{
	foreach ( int frame, frames ) {
		if ( frame != last + (backward ? -1 : 1) )
			return false;
		last = frame;
	}
	return true;
}

QString text( int last, const QList<int> &frames )
{
	QStringList list;
	foreach ( int frame, frames )
		list << QString::number( frame );
	return QString( "after %1: %2" ).arg( last ).arg( list.join( " " ) );
}

}



void TestPlayback::goesOnWithTheNextFrame_data()
{
	QTest::addColumn<bool>( "backward" );
	QTest::addColumn<bool>( "redrawn" );
	QTest::newRow( "forward" ) << false << false;
	QTest::newRow( "forward, redrawn while paused" ) << false << true;
	QTest::newRow( "backward" ) << true << false;
	QTest::newRow( "backward, redrawn while paused" ) << true << true;
}



void TestPlayback::goesOnWithTheNextFrame()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	QFETCH( bool, backward );
	QFETCH( bool, redrawn );
	Player *p = player();
	QVERIFY( p->ok );

	p->play( backward );
	QList<int> before = p->take();
	QVERIFY( !before.isEmpty() );
	int last = before.last();
	if ( redrawn ) {
		// as when a setting changes, or when the effects are shown
		p->sampler->updateFrame();
		p->waitFrames( 1 );
		p->take();
	}
	p->play( backward );
	QList<int> after = p->take();
	if ( !after.isEmpty() && after.first() == last )
		after.removeFirst();
	QVERIFY( after.count() > 2 );
	QVERIFY2( follows( last, after, backward ), qPrintable( text( last, after ) ) );
}



void TestPlayback::stepsOneFrame()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );

	p->play( false );
	int last = p->take().last();
	QList<int> steps;
	for ( int i = 0; i < 3; ++i ) {
		p->sampler->wheelSeek( 1 );
		p->waitFrames( 1 );
		steps << p->take();
	}
	QVERIFY2( steps.count() == 3 && follows( last, steps, false ), qPrintable( text( last, steps ) ) );
}



// as the export does: a seek, then playing at once
void TestPlayback::playsFromWhereItWasJustSent()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );

	for ( int redrawn = 0; redrawn < 2; ++redrawn ) {
		// somewhere far from the start, paused after playing
		p->sampler->slideSeek( 10 * SECONDS );
		p->waitFrames( 1 );
		p->play( false );
		if ( redrawn ) {
			p->sampler->updateFrame();
			p->waitFrames( 1 );
		}
		p->take();
		p->sampler->slideSeek( 0 );
		p->sampler->play( true );
		p->waitFrames( 6 );
		p->sampler->play( false );
		QTest::qWait( 300 );
		QList<int> shown = p->take();
		QVERIFY2( shown.count() > 2 && shown.first() == 0 && shown.last() < 100, qPrintable( text( 0, shown ) ) );
	}
}

