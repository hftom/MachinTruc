// movit and epoxy before any Qt OpenGL header
#include <epoxy/gl.h>

#include <QOpenGLContext>
#include "engine/glworkcontext.h"
#include <QImage>
#include <QTimer>

#include "engine/flowinterpolator.h"
#include "testplayback.h"
#include "testwindow.h"
#include "engine/sampler.h"
#include "engine/thumbnailer.h"
#include "input/input_glsl.h"
#include "engine/metronom.h"
#include "audioout/ao_sdl.h"
#include "input/input_image.h"
#include "input/input_ff.h"
#include "gui/effectdemo.h"
#include "vfx/gltest.h"



namespace {

// A sampler playing a still picture on all the tracks, and the positions, in
// frames, of what it shows. Never deleted: its threads run until the end.
class Player : public QObject
{
public:
	Player() : sampler( new Sampler() ), ok( false ) {
		GLWorkContext *root = hiddenContext( NULL );
		GLWorkContext *composer = hiddenContext( root ), *metronom = hiddenContext( root );
		sampler->setMetronomContext( metronom );
		ok = composer->isSharing() && sampler->setComposerContext( composer );

		// as the video widget does with what it displays
		auto show = [this]( Frame *f ) {
			if ( f->type() == Frame::NONE )
				++noneShown;
			lastDuration = f->profile.getVideoFrameDuration();
			lastShown = qRound( f->pts() / f->profile.getVideoFrameDuration() );
			shown << lastShown;
			if ( f->sample && !f->sample->frames.isEmpty() )
				effects << f->sample->frames[0]->videoFilters.count();
			if ( f->sample ) {
				tracksShown << f->sample->frames.count();
				// a picture of another timeline than the one shown now
				if ( f->sample->frames.count() != sampler->getCurrentScene()->tracks.count() )
					++stalePictures;
			}
			// before giving it back: a corner of the composed picture
			if ( readCorner && f->fbo() ) {
				reader->makeCurrent();
				QVector<uchar> pixels( f->fbo()->width() * f->fbo()->height() * 4 );
				glBindTexture( GL_TEXTURE_2D, f->fbo()->texture() );
				glGetTexImage( GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data() );
				glBindTexture( GL_TEXTURE_2D, 0 );
				reader->doneCurrent();
				corner = qRgb( pixels[0], pixels[1], pixels[2] );
				picture = QImage( pixels.constData(), f->fbo()->width(), f->fbo()->height(), QImage::Format_RGBA8888 ).copy();
				// a quarter of the picture in each direction
				int w = f->fbo()->width(), h = f->fbo()->height();
				for ( int q = 0; q < 4; ++q ) {
					int at = (((1 + 2 * (q / 2)) * h / 4) * w + (1 + 2 * (q % 2)) * w / 4) * 4;
					quarters[q] = qRgb( pixels[at], pixels[at + 1], pixels[at + 2] );
				}
			}
			sampler->getMetronom()->setLastFrame( f );
		};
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
	// the whole picture, upside down
	QImage picture;
	// of the picture: top left, top right, bottom left, bottom right
	QRgb quarters[4] = { 0, 0, 0, 0 };
	GLWorkContext *reader;
	// the number of effects of the first track of each picture shown
	QList<int> effects;
	// the number of tracks of the timeline of each picture shown
	QList<int> tracksShown;
	int stalePictures = 0;
	// pictures which were not made: dropped to catch up, they are not to be shown
	int noneShown = 0;
	// the duration of a picture of the profile of the last one shown
	double lastDuration = 0;
	bool ok;

private:
	GLWorkContext* hiddenContext( GLWorkContext *shared ) {
		return new GLWorkContext( shared ? shared->context() : NULL, QSurfaceFormat::defaultFormat(), this );
	}
};

// A filter which keeps the time it is given
class PtsRecorder : public GLTest
{
public:
	PtsRecorder() : GLTest( "PtsRecorder", "PtsRecorder" ) {}
	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p ) {
		{
			QMutexLocker ml( &mutex );
			seen << pts;
		}
		return GLTest::process( el, pts, src, p );
	}
	QList<double> seen;
	QMutex mutex;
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



// A photo which has not the shape of the project, over a blurred copy of itself:
// only the composer showed it distorted, the effect alone did not
void TestPlayback::blurredBackgroundKeepsTheShapes()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );

	QImage photo( 1500, 1000, QImage::Format_RGB32 );
	photo.fill( QColor( 40, 40, 40 ) );
	{
		QPainter painter( &photo );
		painter.fillRect( 600, 350, 300, 300, Qt::white );
	}
	QVERIFY( photo.save( "threetwo.jpg", "JPG", 95 ) );
	InputImage probe;
	Profile profile;
	QVERIFY( probe.probe( "threetwo.jpg", &profile ) );
	profile.setStreamDuration( 10 * SECONDS );
	static Source *source = new Source( InputBase::IMAGE, "threetwo.jpg", profile );

	// alone on the timeline, the other clips being put back afterwards
	p->sampler->switchMode( true );
	Scene *scene = p->sampler->getCurrentScene();
	QList< QPair<Clip*, int> > others;
	for ( int t = 0; t < scene->tracks.count(); ++t ) {
		while ( scene->tracks[t]->clipCount() ) {
			others << qMakePair( scene->tracks[t]->clipAt( 0 ), t );
			scene->removeClip( others.last().first );
		}
	}
	Clip *clip = scene->createClip( source, 0, 0, 10 * SECONDS );
	QSharedPointer<Filter> filter = FilterCollection::getGlobalInstance()->createVideoFilter( "GLSize" );
	foreach ( Parameter *parameter, filter->getParameters() ) {
		if ( parameter->id == "blurFiller" )
			parameter->value = 1;
	}
	filter->setPosition( 0 );
	filter->setLength( 10 * SECONDS );
	clip->videoFilters.append( filter.staticCast<GLFilter>() );
	scene->addClip( clip, 0 );

	p->readCorner = true;
	p->shown.clear();
	p->sampler->updateFrame();
	p->sampler->slideSeek( 2 * SECONDS );
	p->waitFrames( 2 );
	QTest::qWait( 500 );
	p->readCorner = false;

	scene->removeClip( clip );
	for ( auto &other : others )
		scene->addClip( other.first, other.second );
	p->sampler->updateFrame();
	QTest::qWait( 500 );

	QRect square;
	for ( int y = 0; y < p->picture.height(); ++y ) {
		for ( int x = 0; x < p->picture.width(); ++x ) {
			if ( qRed( p->picture.pixel( x, y ) ) > 200 && qBlue( p->picture.pixel( x, y ) ) > 200 )
				square |= QRect( x, y, 1, 1 );
		}
	}
	QVERIFY( !square.isEmpty() );
	QVERIFY2( qAbs( square.width() - square.height() ) <= 2,
		qPrintable( QString( "%1 x %2" ).arg( square.width() ).arg( square.height() ) ) );
}



void TestPlayback::movingThePlayheadIsHeard()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	AudioOutSDL &ao = sampler->getMetronom()->ao;
	sampler->switchMode( true );
	QTest::qWait( 300 );

	// what is given to the sound card since the last call
	auto heard = [&]() -> QByteArray {
		QTest::qWait( 300 );
		ao.mutex.lock();
		QByteArray data = ao.scrubData, played;
		int offset = ao.scrubOffset;
		ao.mutex.unlock();
		// The sound card is only given to the first output opened by the tests:
		// when this one is another, ask for the sound in its place.
		if ( offset == 0 && !data.isEmpty() ) {
			QByteArray stream( data.size() + 100, 'x' );
			AudioOutSDL::streamRequestCallback( &ao, (uint8_t*)stream.data(), stream.size() );
			// the sound, then silence
			if ( stream != data + QByteArray( 100, 0 ) )
				return QByteArray( "not played" );
		}
		ao.mutex.lock();
		ao.scrubData.clear();
		ao.scrubOffset = 0;
		ao.mutex.unlock();
		return data;
	};
	heard();

	// a fifth of a second of sound, in whole frames of stereo floats
	Profile profile = sampler->getProfile();
	int frame = profile.getAudioSampleRate() / profile.getVideoFrameRate() * 2 * sizeof(float);
	int piece = qRound( profile.getVideoFrameRate() / 5.0 ) * frame;
	sampler->slideSeek( 12 * SECONDS );
	QCOMPARE( heard().size(), piece );
	// the steps of the wheel and the arrows are silent, the piece of sound of each
	// one being a stutter at the pace of the wheel
	for ( int step : { 1, -1, -1, 10, -10 } ) {
		sampler->wheelSeek( step );
		QCOMPARE( heard().size(), 0 );
	}

	// the picture follows the steps although the sound went further
	sampler->slideSeek( 12 * SECONDS );
	heard();
	p->shown.clear();
	const int at = qRound( 12 * SECONDS / profile.getVideoFrameDuration() );
	sampler->wheelSeek( 1 );
	heard();
	sampler->wheelSeek( 1 );
	heard();
	QCOMPARE( p->shown, QList<int>() << at + 1 << at + 2 );
	p->shown.clear();
	sampler->play( true );
	p->waitFrames( 6 );
	sampler->play( false );
	QTest::qWait( 300 );
	QCOMPARE( p->shown.first(), at + 3 );

	// nothing when the playhead is not moved by the user
	sampler->updateFrame();
	QCOMPARE( heard().size(), 0 );
	sampler->slideSeek( 5 * SECONDS, false );
	QCOMPARE( heard().size(), 0 );
	// Moved while playing: heard as when stopped, the playback going on once the
	// moves stop.
	for ( int i = 0; i < 3; ++i ) {
		sampler->play( true );
		QTest::qWait( 200 );
		QVERIFY( sampler->getMetronom()->isPlaying() );
		for ( int move = 0; move < 4; ++move ) {
			sampler->slideSeek( (8 + move) * SECONDS );
			// in less than the delay before the playback goes on
			bool sound = false;
			for ( int k = 0; k < 14 && !sound; ++k ) {
				QTest::qWait( 10 );
				QMutexLocker ml( &ao.mutex );
				sound = ao.scrubData.size() == piece;
			}
			QVERIFY2( sound, qPrintable( QString::number( move ) ) );
			QVERIFY( !sampler->getMetronom()->isPlaying() );
		}
		// the picture of a move before the last one may still be on its way: it is
		// not what is shown after the playback has gone on
		const int resumed = qRound( 11 * SECONDS / profile.getVideoFrameDuration() );
		for ( int k = 0; k < 10 && p->lastShown != resumed; ++k )
			QTest::qWait( 10 );
		p->shown.clear();
		for ( int k = 0; k < 100 && !sampler->getMetronom()->isPlaying(); ++k )
			QTest::qWait( 10 );
		QVERIFY( sampler->getMetronom()->isPlaying() );
		// from where the playhead was left
		p->waitFrames( 3 );
		QVERIFY2( p->shown.first() == resumed || p->shown.first() == resumed + 1, qPrintable( QString::number( p->shown.first() ) ) );
		sampler->play( false );
		QTest::qWait( 300 );
		heard();
	}
	// a stop asked meanwhile is not undone
	sampler->play( true );
	QTest::qWait( 200 );
	sampler->slideSeek( 8 * SECONDS );
	sampler->play( false );
	QTest::qWait( 400 );
	QVERIFY( !sampler->getMetronom()->isPlaying() );
	heard();

	// nor when it is not wanted
	sampler->getMetronom()->setScrubSound( false );
	sampler->slideSeek( 12 * SECONDS );
	QCOMPARE( heard().size(), 0 );
	sampler->getMetronom()->setScrubSound( true );

	// the sound of the file, not only silence
	QFile::remove( "scrub_voice.m4a" );
	QVERIFY( QFile::copy( ":/images/demo/voice.m4a", "scrub_voice.m4a" ) );
	InputFF probe;
	Profile voice;
	QVERIFY( probe.probe( "scrub_voice.m4a", &voice ) );
	static Source *source = new Source( InputBase::FFMPEG, "scrub_voice.m4a", voice );
	sampler->switchMode( false );
	sampler->loadPreview( source );
	heard();
	float loudest = 0;
	for ( int i = 1; i <= 8; ++i ) {
		sampler->slideSeek( i * 0.5 * SECONDS );
		QByteArray data = heard();
		const float *samples = (const float*)data.constData();
		for ( int k = 0; k < data.size() / (int)sizeof(float); ++k )
			loudest = qMax( loudest, qAbs( samples[k] ) );
		// faded at both ends
		if ( !data.isEmpty() )
			QCOMPARE( samples[0], 0.0f );
	}
	QVERIFY2( loudest > 0.05f, qPrintable( QString::number( loudest ) ) );

	// The sound from one frame further is the same, a silent step between or not:
	// what was heard before did not shift the sound against the picture.
	profile = sampler->getProfile();
	frame = profile.getAudioSampleRate() / profile.getVideoFrameRate() * 2 * sizeof(float);
	sampler->slideSeek( 1 * SECONDS );
	QByteArray first = heard();
	sampler->wheelSeek( 1 );
	QCOMPARE( heard().size(), 0 );
	sampler->slideSeek( 1 * SECONDS + profile.getVideoFrameDuration() );
	QByteArray second = heard();
	QVERIFY( first.size() > 3 * frame && second.size() > 3 * frame );
	// apart from the fades and the first samples after a seek
	const float *a = (const float*)(first.constData() + 2 * frame);
	const float *b = (const float*)(second.constData() + frame);
	float difference = 0, level = 0;
	for ( int k = 0; k < frame / (int)sizeof(float); ++k ) {
		difference = qMax( difference, qAbs( a[k] - b[k] ) );
		level = qMax( level, qAbs( a[k] ) );
	}
	QVERIFY2( level > 0.01f && difference < level / 4, qPrintable( QString( "%1 %2" ).arg( difference ).arg( level ) ) );
	sampler->switchMode( true );
}



// Seeking lets the events in: the moves of the mouse waiting meanwhile are taken
// in the middle of it, and must not be overridden by the older one.
void TestPlayback::theLastPositionAskedWins()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	sampler->switchMode( true );
	const double frame = sampler->getProfile().getVideoFrameDuration();

	for ( int round = 0; round < 3; ++round ) {
		sampler->slideSeek( 5 * SECONDS );
		p->waitFrames( 1 );
		QTest::qWait( 200 );
		p->shown.clear();
		// two moves are waiting when the first one is taken
		QTimer::singleShot( 0, p, [sampler](){ sampler->slideSeek( 30 * SECONDS ); } );
		QTimer::singleShot( 0, p, [sampler](){ sampler->slideSeek( 20 * SECONDS ); } );
		sampler->slideSeek( 10 * SECONDS );
		for ( int i = 0; i < 300 && p->shown.isEmpty(); ++i )
			QTest::qWait( 10 );
		QTest::qWait( 300 );
		QVERIFY( !p->shown.isEmpty() );
		QCOMPARE( p->shown.last(), qRound( 20 * SECONDS / frame ) );
	}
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



// another timeline is shown at once: nothing is left of the one before, neither pictures nor sound
void TestPlayback::anotherTimelineShowsAlone()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	AudioOutSDL &ao = sampler->getMetronom()->ao;
	sampler->switchMode( true );
	QTest::qWait( 300 );

	// the timeline of the player has 3 tracks, this one 4
	Scene *other = sampler->addTimeline();
	other->addTrack( 3 );
	Clip *first = sampler->getCurrentScene()->tracks[0]->clipAt( 0 );
	other->addClip( other->createClip( first->getSource(), 0, 0, 60 * SECONDS ), 0 );
	QCOMPARE( other->tracks.count(), 4 );

	int current = 0;
	for ( int playing = 0; playing < 2; ++playing ) {
		for ( int n = 0; n < 4; ++n ) {
			int target = 1 - current;
			int expected = target ? 4 : 3;
			sampler->slideSeek( 20 * SECONDS );
			QTest::qWait( 300 );
			if ( playing )
				sampler->play( true );
			QTest::qWait( 200 );
			ao.mutex.lock();
			ao.scrubData.clear();
			ao.scrubOffset = 0;
			ao.mutex.unlock();
			p->shown.clear();
			p->tracksShown.clear();
			p->stalePictures = 0;

			// as the window does
			QVERIFY( sampler->selectTimeline( target, sampler->currentPTS() ) );
			current = target;
			QTest::qWait( 700 );
			sampler->play( false );
			QTest::qWait( 300 );

			QString what = QString( "playing %1, timeline %2: " ).arg( playing ).arg( target );
			QVERIFY2( !p->tracksShown.isEmpty(), qPrintable( what + "nothing shown" ) );
			QVERIFY2( p->stalePictures == 0, qPrintable( what + QString::number( p->stalePictures ) + " pictures of the timeline left" ) );
			// the pictures of the one left may come first, none after the first of the new one
			bool seenNew = false;
			foreach ( int tracks, p->tracksShown ) {
				seenNew = seenNew || tracks == expected;
				QVERIFY2( !seenNew || tracks == expected, qPrintable( what + "a picture of " + QString::number( tracks ) + " tracks after the new ones" ) );
			}
			QVERIFY2( seenNew, qPrintable( what + "the new timeline is not shown" ) );
			ao.mutex.lock();
			bool silent = ao.scrubData.isEmpty();
			ao.mutex.unlock();
			QVERIFY2( silent, qPrintable( what + "a sound was given" ) );
		}
	}

	if ( current != 0 )
		QVERIFY( sampler->selectTimeline( 0, sampler->currentPTS() ) );
	sampler->removeTimeline( 1 );
	QCOMPARE( sampler->getSceneList().count(), 1 );
}



// An effect page asks for the picture to be drawn again as soon as the player is paused. What is shown
// is still the picture of the timeline left: the new one has to stay where it was.
void TestPlayback::updateRightAfterSwitchingKeepsThePosition()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	sampler->switchMode( true );
	QTest::qWait( 300 );
	const double frame = sampler->getProfile().getVideoFrameDuration();

	Scene *other = sampler->addTimeline();
	Clip *first = sampler->getCurrentScene()->tracks[0]->clipAt( 0 );
	other->addClip( other->createClip( first->getSource(), 0, 0, 60 * SECONDS ), 0 );
	sampler->setScenePTS( other, 5 * SECONDS );

	// the playhead of each, where the window gives it when leaving
	sampler->slideSeek( 20 * SECONDS, false );
	QTest::qWait( 300 );
	for ( int round = 0; round < 6; ++round ) {
		int target = 1 - sampler->timelineIndex();
		double at = target ? 5 * SECONDS : 20 * SECONDS;
		QVERIFY( sampler->selectTimeline( target, p->lastShown * frame ) );
		sampler->updateFrame();
		QTest::qWait( 500 );
		QVERIFY2( p->lastShown == qRound( at / frame ), qPrintable( QString( "round %1: shown at %2 instead of %3" ).arg( round ).arg( p->lastShown ).arg( qRound( at / frame ) ) ) );
	}

	if ( sampler->timelineIndex() != 0 )
		QVERIFY( sampler->selectTimeline( 0, p->lastShown * frame ) );
	sampler->removeTimeline( 1 );
}



// A timeline used as a clip of another is composed, then shown as a picture of a file would be: the same
// as the pictures of its clips put directly in the timeline.
void TestPlayback::timelineInsideAnotherShowsAsItsPictures()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	sampler->switchMode( true );
	QTest::qWait( 300 );

	// four colors, to see how they come out
	QImage picture( 320, 240, QImage::Format_RGB32 );
	picture.fill( Qt::black );
	for ( int y = 0; y < 240; ++y ) {
		for ( int x = 0; x < 320; ++x )
			picture.setPixel( x, y, y < 120 ? ( x < 160 ? qRgb( 220, 30, 30 ) : qRgb( 30, 200, 40 ) ) : ( x < 160 ? qRgb( 30, 60, 220 ) : qRgb( 240, 240, 240 ) ) );
	}
	picture.save( "nested.png" );
	InputImage probe;
	Profile profile;
	QVERIFY( probe.probe( "nested.png", &profile ) );
	Source *image = new Source( InputBase::IMAGE, "nested.png", profile );

	Scene *inner = sampler->addTimeline();
	inner->addClip( inner->createClip( image, 0, 0, 30 * SECONDS ), 0 );
	Scene *direct = sampler->addTimeline();
	direct->addClip( direct->createClip( image, 0, 0, 30 * SECONDS ), 0 );
	Scene *outer = sampler->addTimeline();

	// the inner one as a source, as long as it is
	Profile inside = sampler->getProfile();
	inside.setStreamDuration( 30 * SECONDS );
	inside.setStreamStartTime( 0 );
	inside.setHasVideo( true );
	inside.setHasAudio( false );
	Source *nested = new Source( InputBase::TIMELINE, "timeline:inner", inside, "inner" );
	nested->setTimeline( inner );
	outer->addClip( outer->createClip( nested, 0, 0, 30 * SECONDS ), 0 );

	p->readCorner = true;
	QRgb expected[4];
	for ( int pass = 0; pass < 2; ++pass ) {
		Scene *scene = pass ? outer : direct;
		QVERIFY( sampler->selectTimeline( sampler->getSceneList().indexOf( scene ), 0 ) );
		p->shown.clear();
		sampler->slideSeek( 3 * SECONDS, false );
		p->waitFrames( 1 );
		QTest::qWait( 300 );
		QVERIFY( !p->shown.isEmpty() );
		if ( !pass ) {
			for ( int q = 0; q < 4; ++q )
				expected[q] = p->quarters[q];
			// what is expected is not the black of nothing (the rows of the texture go upward)
			QVERIFY( qBlue( expected[0] ) > 150 && qRed( expected[1] ) > 200 && qRed( expected[2] ) > 150 && qGreen( expected[3] ) > 150 );
		}
		else {
			for ( int q = 0; q < 4; ++q ) {
				QVERIFY2( qAbs( qRed( p->quarters[q] ) - qRed( expected[q] ) ) < 6 && qAbs( qGreen( p->quarters[q] ) - qGreen( expected[q] ) ) < 6
					&& qAbs( qBlue( p->quarters[q] ) - qBlue( expected[q] ) ) < 6,
					qPrintable( QString( "quarter %1: %2 instead of %3" ).arg( q ).arg( p->quarters[q], 0, 16 ).arg( expected[q], 0, 16 ) ) );
			}
		}
	}
	p->readCorner = false;

	// played, forward and backward, stepped, and drawn again as an effect page does
	for ( int round = 0; round < 3; ++round ) {
		sampler->slideSeek( 5 * SECONDS, false );
		QTest::qWait( 200 );
		sampler->play( true );
		p->waitFrames( 20 );
		sampler->play( false );
		QTest::qWait( 200 );
		sampler->updateFrame();
		QTest::qWait( 200 );
		sampler->wheelSeek( 3 );
		QTest::qWait( 200 );
		sampler->wheelSeek( -4 );
		QTest::qWait( 200 );
		sampler->updateFrame();
		sampler->play( true, true );
		p->waitFrames( 20 );
		sampler->play( false );
		QTest::qWait( 300 );
	}
	QVERIFY( !p->shown.isEmpty() );

	// as the second of a transition, drawn again where the transition is
	Scene *joined = sampler->addTimeline();
	joined->addClip( joined->createClip( image, 0, 0, 10 * SECONDS ), 0 );
	joined->addClip( joined->createClip( nested, 8 * SECONDS, 0, 10 * SECONDS ), 0 );
	QVERIFY( joined->tracks[0]->clipAt( 1 )->getTransition() );
	QVERIFY( sampler->selectTimeline( sampler->getSceneList().indexOf( joined ), 0 ) );
	for ( int round = 0; round < 3; ++round ) {
		sampler->slideSeek( 9 * SECONDS, false );
		QTest::qWait( 300 );
		sampler->updateFrame();
		QTest::qWait( 300 );
	}
	QVERIFY( !p->shown.isEmpty() );

	// and played through, forward then backward
	for ( int way = 0; way < 2; ++way ) {
		sampler->slideSeek( (way ? 11.5 : 7.0) * SECONDS, false );
		QTest::qWait( 300 );
		p->shown.clear();
		sampler->play( true, way );
		p->waitFrames( 70 );
		sampler->play( false );
		QTest::qWait( 300 );
		QVERIFY( p->shown.count() > 40 );
		// into the transition, from before it or from after it
		QVERIFY2( way ? p->shown.last() < 10 * 25 : p->shown.last() > 9 * 25, qPrintable( QString( "way %1, ended at %2" ).arg( way ).arg( p->shown.last() ) ) );
	}

	// the one showing is not to show itself
	QVERIFY( outer->shows( inner ) && !inner->shows( outer ) && !outer->shows( outer ) );

	QVERIFY( sampler->selectTimeline( 0, 0 ) );
	while ( sampler->getSceneList().count() > 1 )
		sampler->removeTimeline( 1 );
}



// the sound of the clips of a timeline, heard through a clip of another one, is the sound of those clips in it
void TestPlayback::soundOfATimelineInsideAnother()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	AudioOutSDL &ao = sampler->getMetronom()->ao;
	sampler->switchMode( true );
	QTest::qWait( 300 );

	SoundDemo sound;
	QVERIFY( soundDemo( "AudioVolume", sound ) );
	InputFF input;
	Profile voiceProfile;
	QVERIFY( input.probe( demoFile( sound.voice ), &voiceProfile ) );
	Source *voice = new Source( InputBase::FFMPEG, demoFile( sound.voice ), voiceProfile );
	QVERIFY( voiceProfile.hasAudio() );
	const double length = qMin( voiceProfile.getStreamDuration(), 6 * SECONDS );

	Scene *inner = sampler->addTimeline();
	inner->addClip( inner->createClip( voice, 0, voice->getTrimStart(), length ), 1 );
	Scene *direct = sampler->addTimeline();
	direct->addClip( direct->createClip( voice, 0, voice->getTrimStart(), length ), 1 );
	Scene *outer = sampler->addTimeline();
	outer->addClip( outer->createClip( inner->source(), 0, 0, length ), 2 );
	QVERIFY( inner->source()->getProfile().hasAudio() );

	// the 0.2 s heard where the playhead is put
	auto heard = [&]( Scene *scene, double at ) -> QVector<float> {
		if ( !sampler->selectTimeline( sampler->getSceneList().indexOf( scene ), 0 ) )
			return QVector<float>();
		ao.mutex.lock();
		ao.scrubData.clear();
		ao.scrubOffset = 0;
		ao.mutex.unlock();
		sampler->slideSeek( at );
		QTest::qWait( 700 );
		ao.mutex.lock();
		QByteArray data = ao.scrubData;
		ao.mutex.unlock();
		QVector<float> samples( data.size() / sizeof( float ) );
		memcpy( samples.data(), data.constData(), samples.size() * sizeof( float ) );
		return samples;
	};

	for ( int round = 0; round < 3; ++round ) {
		double at = (0.5 + 0.5 * round) * SECONDS;
		QVector<float> expected = heard( direct, at );
		QVector<float> got = heard( outer, at );
		QVERIFY( !expected.isEmpty() );
		// there is a sound, not a silence
		float peak = 0;
		foreach ( float v, expected )
			peak = qMax( peak, qAbs( v ) );
		QVERIFY2( peak > 0.01f, qPrintable( QString( "round %1: silence in the timeline of reference" ).arg( round ) ) );
		QCOMPARE( got.size(), expected.size() );
		// the same sound: the limiter of the output having a history, the first samples can differ a little
		double ee = 0, dd = 0;
		for ( int i = 0; i < got.size(); ++i ) {
			ee += expected[i] * expected[i];
			dd += (got[i] - expected[i]) * (got[i] - expected[i]);
		}
		QVERIFY2( dd < ee * 0.0004, qPrintable( QString( "round %1: the difference is %2 of the sound" ).arg( round ).arg( sqrt( dd / ee ) ) ) );
	}

	// played through, forward and backward, with its sound
	if ( sampler->getCurrentScene() != outer )
		QVERIFY( sampler->selectTimeline( sampler->getSceneList().indexOf( outer ), 0 ) );
	for ( int way = 0; way < 2; ++way ) {
		sampler->slideSeek( (way ? 4.0 : 1.0) * SECONDS, false );
		QTest::qWait( 300 );
		p->shown.clear();
		sampler->play( true, way );
		p->waitFrames( 40 );
		sampler->play( false );
		QTest::qWait( 300 );
		QVERIFY( p->shown.count() > 20 );
	}

	QVERIFY( sampler->selectTimeline( 0, 0 ) );
	while ( sampler->getSceneList().count() > 1 )
		sampler->removeTimeline( 1 );
}



// the picture of a clip or of a track which is cut is not shown, and comes back when it is given back
void TestPlayback::mutedPictureIsNotShown()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	sampler->switchMode( true );
	Scene *scene = sampler->getCurrentScene();
	p->readCorner = true;

	// the picture, which has a color, is in the second quarter of the width and of the height
	auto shownBlue = [&]() -> int {
		p->quarters[0] = 0;
		p->shown.clear();
		sampler->slideSeek( 5 * SECONDS );
		p->waitFrames( 1 );
		QTest::qWait( 100 );
		return qBlue( p->quarters[0] );
	};
	auto cut = [&]( bool track, bool on ) {
		for ( int t = 0; t < scene->tracks.count(); ++t ) {
			if ( track )
				scene->tracks[t]->setVideoMuted( on );
			else
				scene->tracks[t]->clipAt( 0 )->setVideoMuted( on );
		}
		scene->changed();
	};

	QVERIFY2( shownBlue() > 60, "the picture is not there to begin with" );
	for ( int byTrack = 0; byTrack < 2; ++byTrack ) {
		cut( byTrack, true );
		int cutBlue = shownBlue();
		// played too, the pictures coming from the composer ahead
		p->quarters[0] = qRgb( 255, 255, 255 );
		sampler->play( true );
		p->waitFrames( 8 );
		sampler->play( false );
		QTest::qWait( 200 );
		int playedBlue = qBlue( p->quarters[0] );
		cut( byTrack, false );
		int backBlue = shownBlue();
		QVERIFY2( cutBlue < 20, qPrintable( QString( "%1 cut: %2" ).arg( byTrack ? "track" : "clip" ).arg( cutBlue ) ) );
		QVERIFY2( playedBlue < 20, qPrintable( QString( "%1 cut, played: %2" ).arg( byTrack ? "track" : "clip" ).arg( playedBlue ) ) );
		QVERIFY2( backBlue > 60, qPrintable( QString( "%1 given back: %2" ).arg( byTrack ? "track" : "clip" ).arg( backBlue ) ) );
	}
	p->readCorner = false;
}



// the same for the sound, heard where the playhead is put
void TestPlayback::mutedSoundIsNotHeard()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	AudioOutSDL &ao = sampler->getMetronom()->ao;
	sampler->switchMode( true );
	QTest::qWait( 300 );

	SoundDemo sound;
	QVERIFY( soundDemo( "AudioVolume", sound ) );
	InputFF input;
	Profile voiceProfile;
	QVERIFY( input.probe( demoFile( sound.voice ), &voiceProfile ) );
	Source *voice = new Source( InputBase::FFMPEG, demoFile( sound.voice ), voiceProfile );
	QVERIFY( voiceProfile.hasAudio() );
	const double length = qMin( voiceProfile.getStreamDuration(), 6 * SECONDS );

	Scene *scene = sampler->addTimeline();
	Clip *clip = scene->createClip( voice, 0, voice->getTrimStart(), length );
	scene->addClip( clip, 1 );
	QVERIFY( sampler->selectTimeline( sampler->getSceneList().indexOf( scene ), 0 ) );

	auto peak = [&]() -> float {
		ao.mutex.lock();
		ao.scrubData.clear();
		ao.scrubOffset = 0;
		ao.mutex.unlock();
		sampler->slideSeek( 1 * SECONDS );
		QTest::qWait( 700 );
		ao.mutex.lock();
		QByteArray data = ao.scrubData;
		ao.mutex.unlock();
		const float *samples = (const float*)data.constData();
		float top = 0;
		for ( int i = 0; i < (int)(data.size() / sizeof( float )); ++i )
			top = qMax( top, qAbs( samples[i] ) );
		return top;
	};

	QVERIFY2( peak() > 0.01f, "there is no sound to begin with" );
	clip->setAudioMuted( true );
	scene->changed();
	QVERIFY2( peak() < 0.0001f, "the sound of the clip is heard" );
	clip->setAudioMuted( false );
	scene->changed();
	QVERIFY2( peak() > 0.01f, "the sound of the clip does not come back" );
	scene->tracks[1]->setAudioMuted( true );
	scene->changed();
	QVERIFY2( peak() < 0.0001f, "the sound of the track is heard" );
	// the picture of the clip is not the sound
	scene->tracks[1]->setAudioMuted( false );
	clip->setVideoMuted( true );
	scene->changed();
	QVERIFY2( peak() > 0.01f, "cutting the picture cuts the sound" );

	QVERIFY( sampler->selectTimeline( 0, 0 ) );
	while ( sampler->getSceneList().count() > 1 )
		sampler->removeTimeline( 1 );
}



// Pressing play while the callback of the sound has begun: SDL_PauseAudio waits for the device, which the callback holds while it
// waits for sound, and the sound only comes once play has returned. So go() must not say "running" before it has the device.
void TestPlayback::playDoesNotWaitForSoundWhileTheDeviceIsHeld()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	AudioOutSDL &ao = p->sampler->getMetronom()->ao;
	QVERIFY( !ao.running );

	// the device, as the callback would have it
	SDL_LockAudio();
	struct Go : public QThread {
		AudioOutSDL *ao;
		void run() { ao->go(); }
	} go;
	go.ao = &ao;
	go.start();
	QTest::qWait( 200 );
	ao.mutex.lock();
	bool running = ao.running;
	ao.mutex.unlock();
	bool stillWaiting = go.isRunning();
	SDL_UnlockAudio();
	QVERIFY( go.wait( 5000 ) );
	QVERIFY2( stillWaiting, "go() did not wait for the device" );
	QVERIFY2( !running, "the sound was asked for while go() was still waiting for the device" );
	ao.mutex.lock();
	QVERIFY( ao.running );
	ao.mutex.unlock();
	ao.stop();
}



// the late pictures are told by an event, which can come after the playback has stopped
void TestPlayback::latePicturesToldTooLateAreNotCounted()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Composer *composer = p->sampler->composer;

	p->play( false );
	QCOMPARE( (int)composer->skipFrame, 0 );
	// told once stopped: ignored
	composer->discardFrame( 5 );
	QCOMPARE( (int)composer->skipFrame, 0 );
	// a step or a seek then shows real pictures, not the dropped ones
	int none = p->noneShown;
	p->take();
	p->sampler->wheelSeek( 1 );
	p->waitFrames( 1 );
	p->sampler->slideSeek( 12 * SECONDS );
	p->waitFrames( 1 );
	QVERIFY( !p->take().isEmpty() );
	QCOMPARE( p->noneShown, none );

	// an export wants every picture: no count of what is late is kept, whatever comes
	p->sampler->getMetronom()->setRenderMode( true );
	QVERIFY( !composer->skipAllowed() );
	composer->discardFrame( 5 );
	QCOMPARE( (int)composer->skipFrame, 0 );
	p->sampler->getMetronom()->setRenderMode( false );
	QVERIFY( !composer->skipAllowed() );
}



// asking for the playback in the other direction goes by a message: the composer must be taken for playing meanwhile
void TestPlayback::playingAskedIsPlaying()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	p->play( false );
	QVERIFY( !p->sampler->composer->isPlaying() );
	p->sampler->play( true, true );
	QVERIFY( p->sampler->composer->isPlaying() );
	// and once asked to stop, it is not any more
	p->sampler->play( false );
	QVERIFY( !p->sampler->composer->isPlaying() );
}



// the picture drawn again after an edit, while paused, has the profile of the project
void TestPlayback::redrawnPictureHasTheProfileOfTheProject()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	p->play( false );
	p->sampler->slideSeek( 11 * SECONDS );
	p->waitFrames( 1 );
	Profile profile = p->sampler->getProfile();
	double usual = profile.getVideoFrameDuration();
	// the frames which wait to be used have been made with the profile of before
	profile.setVideoFrameRate( 30 );
	profile.setVideoFrameDuration( MICROSECOND / 30 );
	QVERIFY( p->sampler->setProfile( profile ) );
	p->sampler->slideSeek( 12 * SECONDS );
	p->waitFrames( 1 );
	QVERIFY( qAbs( p->lastDuration - MICROSECOND / 30 ) < 1 );
	// the picture drawn again
	int count = p->shown.count();
	p->sampler->composer->updateFrame();
	for ( int i = 0; i < 300 && p->shown.count() == count; ++i )
		QTest::qWait( 10 );
	QVERIFY( p->shown.count() > count );
	QVERIFY( qAbs( p->lastDuration - MICROSECOND / 30 ) < 1 );
	// back to the profile of the others
	profile.setVideoFrameRate( 25 );
	profile.setVideoFrameDuration( usual );
	p->sampler->setProfile( profile );
}



// the sound is composed at its own pace: when the pictures are at the end of the scene it is finished, so that the sound of an export
// does not end a few pictures too soon
void TestPlayback::soundIsFinishedWhenThePicturesEnd()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	p->play( false );
	Metronom *metronom = p->sampler->getMetronom();
	// what was composed and not heard is given back
	Frame *left;
	while ( (left = metronom->audioFrames.dequeue()) )
		left->release();
	double end = p->sampler->currentSceneDuration();
	double frame = p->sampler->getProfile().getVideoFrameDuration();
	// the sound three pictures behind the end
	p->sampler->reading->ptsAudio = end - 3 * frame;
	p->sampler->composer->finishAudio();
	QVERIFY( p->sampler->currentPTSAudio() >= end - frame / 2 );
	int made = 0;
	while ( (left = metronom->audioFrames.dequeue()) ) {
		++made;
		left->release();
	}
	QCOMPARE( made, 3 );
	// the end of the sound already there: nothing more
	p->sampler->composer->finishAudio();
	QVERIFY( !metronom->audioFrames.dequeue() );
	p->sampler->slideSeek( 10 * SECONDS );
	p->waitFrames( 1 );
}



// stepping back in a timeline which is a clip of another shows the picture of each step
void TestPlayback::steppingBackInANestedTimeline()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	sampler->switchMode( true );
	QTest::qWait( 300 );

	QFile::copy( "test.mp4", "nestedvideo.mp4" );
	InputFF probe;
	Profile profile;
	QVERIFY( probe.probe( "nestedvideo.mp4", &profile ) );
	Source *video = new Source( InputBase::FFMPEG, "nestedvideo.mp4", profile );
	Scene *inner = sampler->addTimeline();
	inner->addClip( inner->createClip( video, 0, 0, 0.5 * SECONDS ), 0 );
	Scene *direct = sampler->addTimeline();
	direct->addClip( direct->createClip( video, 0, 0, 0.5 * SECONDS ), 0 );
	Scene *outer = sampler->addTimeline();
	Profile inside = sampler->getProfile();
	inside.setStreamDuration( 0.5 * SECONDS );
	inside.setStreamStartTime( 0 );
	inside.setHasVideo( true );
	inside.setHasAudio( false );
	Source *nested = new Source( InputBase::TIMELINE, "timeline:steps", inside, "steps" );
	nested->setTimeline( inner );
	outer->addClip( outer->createClip( nested, 0, 0, 0.5 * SECONDS ), 0 );

	p->readCorner = true;
	QList<QRgb> colorsUp[2], colorsDown[2];
	for ( int pass = 0; pass < 2; ++pass ) {
		Scene *scene = pass ? outer : direct;
		QVERIFY( sampler->selectTimeline( sampler->getSceneList().indexOf( scene ), 0 ) );
		sampler->slideSeek( 0.04 * SECONDS, false );
		p->waitFrames( 1 );
		QTest::qWait( 300 );
		QList<int> up, down;
		p->take();
		for ( int i = 0; i < 6; ++i ) {
			sampler->wheelSeek( 1 );
			p->waitFrames( 1 );
			QTest::qWait( 100 );
			up << p->lastShown;
			colorsUp[pass] << p->quarters[0];
		}
		for ( int i = 0; i < 6; ++i ) {
			sampler->wheelSeek( -1 );
			p->waitFrames( 1 );
			QTest::qWait( 100 );
			down << p->lastShown;
			colorsDown[pass] << p->quarters[0];
		}
	}
	p->readCorner = false;
	// the pictures of the steps back are those of the timeline itself, not the last one drawn
	for ( int way = 0; way < 2; ++way ) {
		QList<QRgb> &direct = way ? colorsDown[0] : colorsUp[0], &nested = way ? colorsDown[1] : colorsUp[1];
		QCOMPARE( nested.count(), direct.count() );
		for ( int i = 0; i < direct.count(); ++i ) {
			QVERIFY2( qAbs( qRed( nested[i] ) - qRed( direct[i] ) ) < 6 && qAbs( qGreen( nested[i] ) - qGreen( direct[i] ) ) < 6
				&& qAbs( qBlue( nested[i] ) - qBlue( direct[i] ) ) < 6,
				qPrintable( QString( "%1 step %2: %3 instead of %4" ).arg( way ? "back" : "forward" ).arg( i ).arg( nested[i], 0, 16 ).arg( direct[i], 0, 16 ) ) );
		}
	}

	// the others use the timeline they find
	QVERIFY( sampler->selectTimeline( 0, 0 ) );
	while ( sampler->getSceneList().count() > 1 )
		sampler->removeTimeline( 1 );
	sampler->slideSeek( 10 * SECONDS, false );
	p->waitFrames( 1 );
}



// the clips of a timeline shown in a clip are opened before they are read, as the ones of the timeline shown
void TestPlayback::nestedTimelinePreparesItsInputs()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	Sampler *sampler = p->sampler;
	sampler->switchMode( true );
	QTest::qWait( 300 );

	QFile::copy( "test.mp4", "nestedprepare.mp4" );
	InputFF probe;
	Profile profile;
	QVERIFY( probe.probe( "nestedprepare.mp4", &profile ) );
	Source *video = new Source( InputBase::FFMPEG, "nestedprepare.mp4", profile );
	// one under the playhead, one which comes in a second, one far away
	Scene *inner = sampler->addTimeline();
	Clip *first = inner->createClip( video, 0, 0, 1 * SECONDS ), *soon = inner->createClip( video, 1 * SECONDS, 0, 1 * SECONDS ),
		*late = inner->createClip( video, 20 * SECONDS, 0, 1 * SECONDS );
	inner->addClip( first, 0 );
	inner->addClip( soon, 0 );
	inner->addClip( late, 0 );
	Scene *outer = sampler->addTimeline();
	Profile inside = sampler->getProfile();
	inside.setStreamDuration( 21 * SECONDS );
	inside.setStreamStartTime( 0 );
	inside.setHasVideo( true );
	inside.setHasAudio( false );
	Source *nested = new Source( InputBase::TIMELINE, "timeline:prepare", inside, "prepare" );
	nested->setTimeline( inner );
	Clip *shown = outer->createClip( nested, 0, 0, 21 * SECONDS );
	outer->addClip( shown, 0 );

	QVERIFY( sampler->selectTimeline( sampler->getSceneList().indexOf( outer ), 0 ) );
	sampler->slideSeek( 0.04 * SECONDS, false );
	p->waitFrames( 1 );
	QTest::qWait( 300 );
	sampler->prepareInputs();

	InputBase *in = sampler->reading->input( shown );
	QVERIFY( in && in->getType() == InputBase::TIMELINE );
	ScenePlayer *player = static_cast<InputTimeline*>( in )->scenePlayer();
	QVERIFY( player );
	QVERIFY( player->input( first ) );
	// not read yet, and not before it is needed
	QVERIFY( player->input( soon ) );
	QVERIFY( !player->input( late ) );

	// going back to the place of the last one, it is the one before which is ahead
	sampler->slideSeek( 20.5 * SECONDS, false );
	p->waitFrames( 1 );
	QTest::qWait( 300 );
	sampler->prepareInputs();
	in = sampler->reading->input( shown );
	QVERIFY( in );
	player = static_cast<InputTimeline*>( in )->scenePlayer();
	QVERIFY( player->input( late ) );
	QVERIFY( !player->input( first ) );

	QVERIFY( sampler->selectTimeline( 0, 0 ) );
	while ( sampler->getSceneList().count() > 1 )
		sampler->removeTimeline( 1 );
	sampler->slideSeek( 10 * SECONDS, false );
	p->waitFrames( 1 );
}



// the thumbnail of a source frees its picture once: a second time is a crash in the thread of the thumbnails
void TestPlayback::thumbnailsOfSourcesAreMadeOnce()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	QImage picture( 160, 90, QImage::Format_RGB32 );
	picture.fill( Qt::darkMagenta );
	QVERIFY( picture.save( "thumbsource.png" ) );
	InputImage image;
	Profile imageProfile;
	QVERIFY( image.probe( "thumbsource.png", &imageProfile ) );
	QFile::copy( "test.mp4", "thumbvideo.mp4" );
	InputFF video;
	Profile videoProfile;
	QVERIFY( video.probe( "thumbvideo.mp4", &videoProfile ) );

	Thumbnailer thumbnailer;
	p->reader->makeCurrent();
	for ( int round = 0; round < 3; ++round ) {
		ThumbRequest first( NULL, InputBase::IMAGE, "thumbsource.png", imageProfile, 0 );
		thumbnailer.makeThumb( first );
		QVERIFY( !first.thumb.isNull() );
		ThumbRequest second( NULL, InputBase::FFMPEG, "thumbvideo.mp4", videoProfile, videoProfile.getStreamStartTime() + 5 * videoProfile.getVideoFrameDuration() );
		thumbnailer.makeThumb( second );
		QVERIFY( !second.thumb.isNull() );
	}
	p->reader->doneCurrent();
}



// The picture drawn again while paused is the one on screen, not the one which the composer, ahead of it, is about to make: for what
// moves with the time (the rolling credits) the screen would jump forward when pausing, then back when playing again.
// the pictures of an export are read from the texture of the composer, rows upward, and written from the top
void TestPlayback::exportedPictureIsUpright()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );

	QImage image( 640, 360, QImage::Format_RGB32 );
	image.fill( Qt::black );
	{
		QPainter painter( &image );
		painter.fillRect( 0, 0, 640, 180, Qt::white );
	}
	QVERIFY( image.save( "halves.png" ) );
	InputImage probe;
	Profile profile;
	QVERIFY( probe.probe( "halves.png", &profile ) );
	profile.setStreamDuration( 10 * SECONDS );
	static Source *source = new Source( InputBase::IMAGE, "halves.png", profile );

	// alone on the timeline, the other clips being put back afterwards
	p->sampler->switchMode( true );
	Scene *scene = p->sampler->getCurrentScene();
	QList< QPair<Clip*, int> > others;
	for ( int t = 0; t < scene->tracks.count(); ++t ) {
		while ( scene->tracks[t]->clipCount() ) {
			others << qMakePair( scene->tracks[t]->clipAt( 0 ), t );
			scene->removeClip( others.last().first );
		}
	}
	Clip *clip = scene->createClip( source, 0, 0, 10 * SECONDS );
	scene->addClip( clip, 0 );
	p->sampler->updateFrame();
	p->sampler->slideSeek( 0 );
	p->waitFrames( 1 );

	Metronom *metronom = p->sampler->getMetronom();
	metronom->setRenderMode( true );
	p->sampler->play( true, false );
	Frame *f = NULL;
	for ( int i = 0; i < 500 && !f; ++i ) {
		f = metronom->encodeVideoFrames.dequeue();
		if ( !f )
			QTest::qWait( 10 );
	}
	int top = -1, bottom = -1;
	if ( f ) {
		int w = f->profile.getVideoWidth(), h = f->profile.getVideoHeight();
		top = f->data()[(h / 4) * w + w / 2];
		bottom = f->data()[(3 * h / 4) * w + w / 2];
		f->release();
	}
	p->sampler->play( false );
	QTest::qWait( 300 );
	while ( (f = metronom->encodeVideoFrames.dequeue()) )
		f->release();
	metronom->setRenderMode( false );

	scene->removeClip( clip );
	for ( auto &other : others )
		scene->addClip( other.first, other.second );
	p->sampler->updateFrame();
	QTest::qWait( 500 );

	QVERIFY2( top > 200 && bottom < 50, qPrintable( QString( "top %1, bottom %2" ).arg( top ).arg( bottom ) ) );
}



// a clip at a quarter of the speed, exported: its pictures are those of the file shown again, or mixed when asked
void TestPlayback::slowClipIsMixedInTheExport()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );

	QFile::remove( "slowvideo.mp4" );
	QVERIFY( QFile::copy( "test.mp4", "slowvideo.mp4" ) );
	InputFF probe;
	Profile profile;
	QVERIFY( probe.probe( "slowvideo.mp4", &profile ) );
	static Source *source = new Source( InputBase::FFMPEG, "slowvideo.mp4", profile );

	p->sampler->switchMode( true );
	Scene *scene = p->sampler->getCurrentScene();
	QList< QPair<Clip*, int> > others;
	for ( int t = 0; t < scene->tracks.count(); ++t ) {
		while ( scene->tracks[t]->clipCount() ) {
			others << qMakePair( scene->tracks[t]->clipAt( 0 ), t );
			scene->removeClip( others.last().first );
		}
	}

	// the 14 pictures of the file, shown for 4 each; the values of the middle of the pictures which come out
	auto exported = [&]( bool blend, bool reversed, bool flow = false ) {
		QList<int> values;
		Clip *clip = scene->createClip( source, 0, 0, 14 * SECONDS / 25 * 4 );
		clip->setSpeed( reversed ? -0.25 : 0.25 );
		clip->setSpeedBlend( blend );
		clip->setSpeedFlow( flow );
		scene->addClip( clip, 0 );
		p->sampler->updateFrame();
		p->sampler->slideSeek( 0 );
		p->waitFrames( 1 );
		Metronom *metronom = p->sampler->getMetronom();
		metronom->setRenderMode( true );
		p->sampler->play( true, false );
		for ( int i = 0; i < 1000 && values.count() < 40; ++i ) {
			Frame *f = metronom->encodeVideoFrames.dequeue();
			if ( !f ) {
				QTest::qWait( 10 );
				continue;
			}
			int w = f->profile.getVideoWidth(), h = f->profile.getVideoHeight();
			values << f->data()[(h / 2) * w + w / 2];
			f->release();
		}
		p->sampler->play( false );
		QTest::qWait( 300 );
		Frame *f;
		while ( (f = metronom->encodeVideoFrames.dequeue()) )
			f->release();
		metronom->setRenderMode( false );
		scene->removeClip( clip );
		return values;
	};
	QList<int> plain = exported( false, false );
	QList<int> mixed = exported( true, false );
	QList<int> plainBack = exported( false, true );
	QList<int> mixedBack = exported( true, true );
	int madeBefore = FlowInterpolator::made();
	QList<int> flowed = exported( true, false, true );
	QList<int> flowedBack = exported( true, true, true );
	// by the optical flow, not by the mix which stands for it where it cannot be made
	QVERIFY( FlowInterpolator::made() >= madeBefore + 60 );

	for ( auto &other : others )
		scene->addClip( other.first, other.second );
	p->sampler->updateFrame();
	QTest::qWait( 500 );

	// the file has no motion: the pictures by the optical flow are the mix. Its colors are made apart from the chain of the composer:
	// its matrix and its range must give what that chain gives
	for ( int i = 0; i < 40; ++i ) {
		QVERIFY2( qAbs( flowed[i] - mixed[i] ) <= 3, qPrintable( QString( "forward, picture %1: %2 and %3" ).arg( i ).arg( flowed[i] ).arg( mixed[i] ) ) );
		QVERIFY2( qAbs( flowedBack[i] - mixedBack[i] ) <= 3, qPrintable( QString( "reversed, picture %1: %2 and %3" ).arg( i ).arg( flowedBack[i] ).arg( mixedBack[i] ) ) );
	}

	// a picture of the file shown 4 times: about 10 different values in 40 pictures, and a lot more when they are mixed,
	// whichever way the clip goes
	struct { const char *what; QList<int> values; bool mix; } runs[] = {
		{ "forward", plain, false }, { "forward, mixed", mixed, true }, { "reversed", plainBack, false }, { "reversed, mixed", mixedBack, true },
		{ "forward, optical flow", flowed, true }, { "reversed, optical flow", flowedBack, true } };
	for ( auto &run : runs ) {
		QVERIFY2( run.values.count() == 40, run.what );
		int distinct = QSet<int>( run.values.begin(), run.values.end() ).count();
		if ( run.mix )
			QVERIFY2( distinct >= 25, qPrintable( QString( "%1: %2" ).arg( run.what ).arg( distinct ) ) );
		else
			QVERIFY2( distinct <= 12, qPrintable( QString( "%1: %2" ).arg( run.what ).arg( distinct ) ) );
	}
}



void TestPlayback::pictureDrawnAgainWhilePausedIsTheOneShown()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );

	QSharedPointer<PtsRecorder> recorder( new PtsRecorder() );
	Clip *clip = p->sampler->getCurrentScene()->tracks[0]->clipAt( 0 );
	recorder->setPosition( 0 );
	recorder->setPositionOffset( 0 );
	recorder->setLength( 60 * SECONDS );
	clip->videoFilters.append( recorder );
	// the filter is taken away whatever happens
	struct Away {
		Clip *clip;
		QSharedPointer<PtsRecorder> filter;
		~Away() { clip->videoFilters.remove( filter ); }
	} away = { clip, recorder };

	p->sampler->slideSeek( 10 * SECONDS );
	p->waitFrames( 1 );
	p->play( false );
	// what is on screen, the composer being ahead of it
	Frame *shown = p->sampler->getMetronom()->getLastFrame();
	QVERIFY( shown );
	double shownPts = shown->pts();
	QVERIFY( p->sampler->currentPTS() > shownPts + shown->profile.getVideoFrameDuration() );

	recorder->seen.clear();
	p->sampler->updateFrame();
	p->waitFrames( 1 );
	QTest::qWait( 100 );
	QVERIFY( !recorder->seen.isEmpty() );
	QCOMPARE( recorder->seen.last(), shownPts );
}



// The engine reads the tracks while the interface walks them (it takes a copy of the list to draw the clips): the list is shared then,
// and a read which could write (the operator[] of a list which is not const detaches it) would free what the interface is reading.
void TestPlayback::engineReadsTheTracksWithoutDetachingThem()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Player *p = player();
	QVERIFY( p->ok );
	p->play( false );
	Scene *scene = p->sampler->getCurrentScene();
	QList<Track*> held = scene->tracks;
	QVERIFY( held.d == scene->tracks.d );
	// what the composer does for each picture
	p->sampler->prepareInputs();
	QVERIFY( held.d == scene->tracks.d );
	Frame frame;
	p->sampler->getVideoTracks( &frame );
	QVERIFY( held.d == scene->tracks.d );
	p->sampler->getAudioTracks( &frame, 1920 );
	QVERIFY( held.d == scene->tracks.d );
	p->sampler->updateVideoFrame( &frame );
	QVERIFY( held.d == scene->tracks.d );
	p->sampler->slideSeek( 10 * SECONDS );
	p->waitFrames( 1 );
}



// every pattern of the sources draws something, at several times (the images are saved where MIRES_DIR says)
void TestPlayback::everyPatternDraws_data()
{
	QTest::addColumn<QString>( "name" );
	foreach ( QString name, QStringList() << "Blank" << "OpticalFiber" << "LaserGrid" << "Warp" << "Warp2" << "Clouds"
		<< "Chladni" << "Caustics" << "Marbling" << "MeshGradient" << "Magma" << "Bokeh" << "OilSlick" << "Ink" << "LightRays" << "ColorBars" << "ZonePlate" << "Siemens" )
		QTest::newRow( qPrintable( name ) ) << name;
}



void TestPlayback::everyPatternDraws()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	QFETCH( QString, name );
	Player *p = player();
	QVERIFY( p->ok );
	Thumbnailer thumbnailer;
	p->reader->makeCurrent();
	QString dir = qEnvironmentVariable( "MIRES_DIR" );
	double times[] = { 0.0, 2.5, 7.0 };
	for ( int k = 0; k < 3; ++k ) {
		InputGLSL in;
		Profile profile;
		QVERIFY( in.probe( "GLSL_" + name, &profile ) );
		in.setProfile( profile, profile );
		in.open( "GLSL_" + name );
		in.seekTo( times[k] * MICROSECOND );
		Frame *f = in.getVideoFrame();
		QVERIFY( f );
		// the pictures of the thumbnails of the sources are 640 x 360 here
		QImage image = thumbnailer.getSourceThumb( f, false, 8 );
		QVERIFY( !image.isNull() );
		if ( !dir.isEmpty() )
			image.save( QString( "%1/%2_%3.png" ).arg( dir ).arg( name ).arg( k ) );
		// not one color: it varies
		double sum = 0, sum2 = 0;
		int n = 0;
		for ( int y = 0; y < image.height(); y += 3 )
			for ( int x = 0; x < image.width(); x += 3 ) {
				double l = qGray( image.pixel( x, y ) );
				sum += l;
				sum2 += l * l;
				++n;
			}
		double mean = sum / n, var = sum2 / n - mean * mean;
		if ( name != "Blank" )
			QVERIFY2( var > 4.0, qPrintable( QString( "%1 at %2 s: variance %3" ).arg( name ).arg( times[k] ).arg( var ) ) );
	}
	p->reader->doneCurrent();
}
