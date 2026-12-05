// movit and epoxy before any Qt OpenGL header
#include <epoxy/gl.h>

#include <QGLWidget>
#include <QGLContext>
#include <QImage>

#include "testplayback.h"
#include "testwindow.h"
#include "engine/sampler.h"
#include "engine/metronom.h"
#include "input/input_image.h"
#include "input/input_ff.h"
#include "gui/effectdemo.h"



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
			lastShown = qRound( f->pts() / f->profile.getVideoFrameDuration() );
			shown << lastShown;
			if ( f->sample && !f->sample->frames.isEmpty() )
				effects << f->sample->frames[0]->videoFilters.count();
			// before giving it back: a corner of the composed picture
			if ( readCorner && f->fbo() ) {
				reader->makeCurrent();
				QVector<uchar> pixels( f->fbo()->width() * f->fbo()->height() * 4 );
				glBindTexture( GL_TEXTURE_2D, f->fbo()->texture() );
				glGetTexImage( GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data() );
				glBindTexture( GL_TEXTURE_2D, 0 );
				reader->doneCurrent();
				corner = qRgb( pixels[0], pixels[1], pixels[2] );
			}
			sampler->getMetronom()->setLastFrame( f );
		};
		root->setObjectName( "root" );
		reader = root;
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
	int lastShown = -1;
	bool readCorner = false;
	QRgb corner = 0;
	QGLWidget *reader;
	// the number of effects of the first track of each picture shown
	QList<int> effects;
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




// as the player does for the demonstration of an effect
// the preview left while it plays, as a click on the timeline does during a
// demonstration
void TestPlayback::timelineKeepsItsPlayhead_data()
{
	QTest::addColumn<bool>( "played" );
	QTest::newRow( "seeked" ) << false;
	QTest::newRow( "played then paused" ) << true;
}



void TestPlayback::timelineKeepsItsPlayhead()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	QFETCH( bool, played );
	Player *p = player();
	QVERIFY( p->ok );
	p->sampler->switchMode( true );
	p->sampler->slideSeek( 20 * SECONDS );
	p->waitFrames( 1 );
	if ( played )
		p->play( false );
	p->take();
	// what the playhead shows
	const int playhead = p->lastShown;

	InputImage probe;
	Profile profile;
	QVERIFY( probe.probe( "playback.png", &profile ) );
	static Source *other = new Source( InputBase::IMAGE, "playback.png", profile );
	p->sampler->switchMode( false );
	p->sampler->setSource( other, 0 );
	p->waitFrames( 1 );
	p->sampler->play( true );
	p->waitFrames( 25 );
	p->shown.clear();
	p->sampler->switchMode( true );
	QTest::qWait( 500 );
	QList<int> after = p->take();
	QVERIFY( !after.isEmpty() );
	// maybe what was left of the preview, but the timeline picture at the end
	QVERIFY2( p->lastShown == playhead, qPrintable( text( playhead, after ) ) );
}



// what a demonstration leaves transparent shows a checkerboard, a source black
void TestPlayback::checkerboardBehindADemonstration()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );

	InputImage probe;
	Profile profile;
	QVERIFY( probe.probe( DEMOPICTURE, &profile ) );
	profile.setStreamDuration( DEMOLENGTH );
	static Source *source = new Source( InputBase::IMAGE, DEMOPICTURE, profile );
	p->sampler->switchMode( false );
	p->readCorner = true;
	// a smaller picture, nothing around it
	for ( const char *id : { "GLSize", "GLCrop" } ) {
		p->corner = 0;
		p->shown.clear();
		p->sampler->setDemo( source, demoFilters( id ) );
		p->waitFrames( 1 );
		// the effect comes after the first second
		p->sampler->slideSeek( 2 * SECONDS );
		p->waitFrames( 1 );
		QVERIFY2( qRed( p->corner ) > 60 && qRed( p->corner ) == qBlue( p->corner ),
			qPrintable( QString( "%1: %2" ).arg( id ).arg( QColor( p->corner ).name() ) ) );
	}
	// the same filters out of a demonstration: black around
	p->shown.clear();
	p->sampler->setSource( source, 0 );
	p->sampler->preview->tracks[0]->clipAt( 0 )->videoFilters.append( demoFilters( "GLSize" ).first() );
	p->sampler->preview->tracks[0]->clipAt( 0 )->videoFilters.at( 0 )->setPositionOffset( 0 );
	p->sampler->updateFrame();
	p->sampler->slideSeek( 0 );
	p->waitFrames( 2 );
	QVERIFY2( qRed( p->corner ) < 20, qPrintable( QColor( p->corner ).name() ) );
	p->readCorner = false;
	p->sampler->switchMode( true );
	QTest::qWait( 500 );
}



void TestPlayback::demonstrationPlaysAgain()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );

	InputImage probe;
	Profile profile;
	QVERIFY( probe.probe( DEMOPICTURE, &profile ) );
	QCOMPARE( profile.getVideoWidth(), 1280 );
	profile.setStreamDuration( DEMOLENGTH );
	static Source *source = new Source( InputBase::IMAGE, DEMOPICTURE, profile );
	const int last = DEMOLENGTH / profile.getVideoFrameDuration() - 1;

	p->sampler->switchMode( false );
	p->shown.clear();
	p->effects.clear();
	p->sampler->setDemo( source, demoFilters( "GLBlur" ) );
	QVERIFY( p->sampler->play( true ) || p->sampler->getMetronom()->isPlaying() );
	for ( int i = 0; i < 1200 && (p->shown.isEmpty() || p->shown.last() < last - 2); ++i )
		QTest::qWait( 10 );
	QVERIFY2( p->shown.last() >= last - 2, qPrintable( text( 0, p->shown ) ) );
	// the picture alone first, then with the effect
	QCOMPARE( p->effects.first(), 0 );
	QCOMPARE( p->effects.last(), 1 );

	p->sampler->play( false );
	QTest::qWait( 300 );

	// then again and again, restarted from the positions told while showing,
	// as in the window
	DemoLoop loop( p->sampler );
	int restarts = 0;
	loop.restarted = [&](){ ++restarts; };
	QObject::connect( p->sampler->getMetronom(), &Metronom::currentFramePts, &loop, [&]( double d ){ loop.shown( d ); } );
	p->shown.clear();
	p->sampler->slideSeek( 0 );
	p->sampler->play( true );
	loop.setRunning( true );
	for ( int i = 0; i < 1800 && restarts < 2; ++i )
		QTest::qWait( 10 );
	QCOMPARE( restarts, 2 );
	p->shown.clear();
	p->waitFrames( 10 );
	loop.setRunning( false );
	p->sampler->play( false );
	QTest::qWait( 300 );
	// from the start again
	QVERIFY2( p->shown.count() > 5 && p->shown.first() < 20 && p->shown.last() < 60, qPrintable( text( 0, p->shown ) ) );
	// with a sound on another track under the picture
	SoundDemo sound;
	QVERIFY( soundDemo( "AudioVolume", sound ) );
	InputFF input;
	Profile soundProfile;
	QVERIFY( input.probe( demoFile( sound.voice ), &soundProfile ) );
	static Source *voice = new Source( InputBase::FFMPEG, demoFile( sound.voice ), soundProfile );
	QList<PreviewSound> sounds;
	sounds << PreviewSound{ voice, sound.filters };
	p->shown.clear();
	p->sampler->setDemo( source, soundDemoTexts( "a", "b", sound.part ), sounds, 2 * sound.part );
	p->waitFrames( 1 );
	p->sampler->play( true );
	p->waitFrames( 30 );
	p->sampler->play( false );
	QVERIFY2( p->shown.count() > 20 && p->shown.last() > 15, qPrintable( text( 0, p->shown ) ) );
	QCOMPARE( p->sampler->preview->tracks.count(), 2 );

	p->sampler->switchMode( true );
	// the threads are never stopped: no picture must be drawn while quitting
	QTest::qWait( 500 );
}
