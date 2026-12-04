#include <math.h>

#include <QFile>

#include "engine/filter.h"
#include "engine/parameter.h"
#include "engine/source.h"
#include "input/input_ff.h"
#include "input/rotation.h"
#include "vfx/cubelut.h"
#include "vfx/curves.h"
#include "vfx/subtitles.h"

#include "testformats.h"



// An effect with one animatable parameter, to read its value at a time.
class AnimatedFilter : public Filter
{
public:
	AnimatedFilter() : Filter( "test", "test" ) {
		param = addParameter( "v", "v", Parameter::PDOUBLE, 0.0, 0.0, 1.0, true );
	}
	double valueAt( double pts ) { return getParamValue( param, pts ).toDouble(); }

	Parameter *param;
};



static void writeFile( const QString &path, const QByteArray &content )
{
	QFile file( path );
	QVERIFY( file.open( QIODevice::WriteOnly ) );
	file.write( content );
}



void TestFormats::curvesIdentityByDefault()
{
	CurveSet set;
	for ( int c = 0; c < CurveSet::COUNT; ++c ) {
		for ( double x = 0; x <= 1.0; x += 0.1 )
			QVERIFY( fabs( set.valueAt( c, x ) - x ) < 1e-9 );
	}
}



void TestFormats::curvesStringRoundTrip()
{
	CurveSet set;
	set.curves[CurveSet::RED].points.clear();
	set.curves[CurveSet::RED].points << QPointF( 0.1, 0 ) << QPointF( 0.5, 0.7 ) << QPointF( 1, 0.9 );
	CurveSet back = CurveSet::fromString( set.toString() );
	for ( int c = 0; c < CurveSet::COUNT; ++c )
		QCOMPARE( back.curves[c].points, set.curves[c].points );
	// anything unreadable is left to the identity
	QCOMPARE( CurveSet::fromString( "garbage" ).toString(), CurveSet().toString() );
}



void TestFormats::curvesNeverOvershoot()
{
	Curve curve;
	curve.points.clear();
	curve.points << QPointF( 0, 0 ) << QPointF( 0.2, 0.8 ) << QPointF( 0.4, 0.82 ) << QPointF( 1, 1 );
	double previous = 0;
	for ( double x = 0; x <= 1.0; x += 0.001 ) {
		double y = curve.valueAt( x );
		QVERIFY( y >= previous - 1e-9 && y <= 1 );
		previous = y;
	}
}



void TestFormats::builtinLutsLoad()
{
	QVERIFY( !CubeLut::builtinIds().isEmpty() );
	foreach ( QString id, CubeLut::builtinIds() ) {
		QSharedPointer<CubeLut> lut = CubeLut::load( id );
		QVERIFY2( !lut.isNull(), qPrintable( id ) );
		QCOMPARE( lut->data.count(), lut->size * lut->size * lut->size * 3 );
	}
}



void TestFormats::cubeFileLoads()
{
	// 2x2x2, red varying fastest, inverting the colors
	QByteArray cube = "# comment\nTITLE \"invert\"\nLUT_3D_SIZE 2\n";
	for ( int i = 0; i < 8; ++i )
		cube += QString( "%1 %2 %3\n" ).arg( 1 - (i & 1) ).arg( 1 - ((i >> 1) & 1) ).arg( 1 - (i >> 2) ).toLatin1();
	writeFile( "invert.cube", cube );
	QSharedPointer<CubeLut> lut = CubeLut::load( "invert.cube" );
	QVERIFY( !lut.isNull() );
	QCOMPARE( lut->size, 2 );
	QCOMPARE( lut->data[0], 1.0f );
	QCOMPARE( lut->data[3], 0.0f );  // second entry: red input, no red output
}



void TestFormats::cubeFileRejected()
{
	writeFile( "short.cube", "LUT_3D_SIZE 4\n0 0 0\n1 1 1\n" );
	QVERIFY( CubeLut::load( "short.cube" ).isNull() );
	QVERIFY( CubeLut::load( "missing.cube" ).isNull() );
}



void TestFormats::subtitlesParsed()
{
	writeFile( "good.srt",
		"1\r\n00:00:01,000 --> 00:00:03,500\r\nFirst line\r\nsecond line\r\n\r\n"
		"2\r\n00:00:04,000 --> 00:00:06,000\r\n<i>With</i> markup\r\n\r\n"
		"3\r\n00:01:02,250 --> 00:01:05,000\r\nLast\r\n" );
	QSharedPointer<const Subtitles> s = Subtitles::load( "good.srt" );
	QVERIFY( !s.isNull() );
	QCOMPARE( s->entries.count(), 3 );
	QCOMPARE( s->entries[0].text, QString( "First line\nsecond line" ) );
	QCOMPARE( s->entries[1].text, QString( "With markup" ) );
	QCOMPARE( s->entries[2].start, 62.25 );
	QCOMPARE( s->indexAt( 0.5 ), -1 );
	QCOMPARE( s->indexAt( 1.0 ), 0 );
	QCOMPARE( s->indexAt( 3.7 ), -1 );
	QCOMPARE( s->indexAt( 5 ), 1 );
	QCOMPARE( s->indexAt( 63 ), 2 );
	QCOMPARE( s->indexAt( 70 ), -1 );
}



void TestFormats::subtitlesEncodings()
{
	writeFile( "latin.srt", "1\n00:00:00,000 --> 00:00:01,000\n\xe9t\xe9\n" );
	writeFile( "utf8.srt", "1\n00:00:00,000 --> 00:00:01,000\n\xc3\xa9t\xc3\xa9\n" );
	writeFile( "bad.srt", "this is not a subtitle file\n" );
	QCOMPARE( Subtitles::load( "latin.srt" )->entries[0].text, QString::fromUtf8( "été" ) );
	QCOMPARE( Subtitles::load( "utf8.srt" )->entries[0].text, QString::fromUtf8( "été" ) );
	QVERIFY( Subtitles::load( "bad.srt" ).isNull() );
	QVERIFY( Subtitles::load( "missing.srt" ).isNull() );
}



void TestFormats::animationInterpolation()
{
	const int types[] = { AnimationKey::LINEAR, AnimationKey::CURVE, AnimationKey::EASEIN, AnimationKey::EASEOUT };
	for ( int type : types ) {
		QCOMPARE( AnimationKey::interpolate( type, 2, 6, 0 ), 2.0 );
		QCOMPARE( AnimationKey::interpolate( type, 2, 6, 1 ), 6.0 );
	}
	QCOMPARE( AnimationKey::interpolate( AnimationKey::LINEAR, 2, 6, 0.5 ), 4.0 );
	QCOMPARE( AnimationKey::interpolate( AnimationKey::CONSTANT, 2, 6, 0.9 ), 2.0 );
	// slow start, slow end
	QVERIFY( AnimationKey::interpolate( AnimationKey::EASEIN, 0, 1, 0.25 ) < 0.25 );
	QVERIFY( AnimationKey::interpolate( AnimationKey::EASEOUT, 0, 1, 0.75 ) > 0.75 );
}



// The first key is the value of the first frame of the effect and the last key the value of its last frame
// (the effect isn't active at its end).
void TestFormats::animationEndsOnTheLastFrame()
{
	const double fd = 40000;
	Filter::setFrameDuration( fd );

	AnimatedFilter f;
	f.setPosition( 1000000 );
	f.setLength( 100 * fd );
	f.param->graph.keys << AnimationKey( AnimationKey::LINEAR, 0, 0.0 ) << AnimationKey( AnimationKey::LINEAR, 1, 1.0 );

	QVERIFY( fabs( f.valueAt( 1000000 ) - 0.0 ) < 1e-9 );
	QVERIFY( fabs( f.valueAt( 1000000 + 99 * fd ) - 1.0 ) < 1e-9 );
	QVERIFY( fabs( f.valueAt( 1000000 + 99 * fd / 2 ) - 0.5 ) < 1e-9 );

	// an effect of one frame shows its first key
	f.setLength( fd );
	QVERIFY( fabs( f.valueAt( 1000000 ) - 0.0 ) < 1e-9 );
}



// Cut in two, each part keeps the values of its frames: the first one ends on the frame before the cut and the second
// one starts on the frame after it.
void TestFormats::animationSplitKeepsTheValues()
{
	const double fd = 40000;
	Filter::setFrameDuration( fd );

	AnimatedFilter whole, first, second;
	whole.setPosition( 0 );
	whole.setLength( 100 * fd );
	whole.param->graph.keys << AnimationKey( AnimationKey::LINEAR, 0, 0.0 ) << AnimationKey( AnimationKey::LINEAR, 0.5, 1.0 )
		<< AnimationKey( AnimationKey::LINEAR, 1, 0.0 );
	AnimationGraph original = whole.param->graph;

	// the whole animation is the reference: its value at each frame
	double expected[100];
	for ( int i = 0; i < 100; ++i )
		expected[i] = whole.valueAt( i * fd );

	whole.splitParameters( &second, 40 * fd );
	first.param->graph = whole.param->graph;
	whole.param->graph = original;

	first.setPosition( 0 );
	first.setLength( 40 * fd );
	second.setPosition( 40 * fd );
	second.setLength( 60 * fd );

	for ( int i = 0; i < 40; ++i )
		QVERIFY2( fabs( first.valueAt( i * fd ) - expected[i] ) < 1e-6, qPrintable( QString( "first part, frame %1" ).arg( i ) ) );
	for ( int i = 40; i < 100; ++i )
		QVERIFY2( fabs( second.valueAt( i * fd ) - expected[i] ) < 1e-6, qPrintable( QString( "second part, frame %1" ).arg( i ) ) );
}



// 25 to 50 images per second: the frames of the old rate are frames of the new one, nothing moves.
void TestFormats::animationRemapOnDoubleRate()
{
	AnimatedFilter f;
	const double length = 100 * 40000, span = length - 40000;
	f.param->graph.keys << AnimationKey( AnimationKey::LINEAR, 0, 0.0 ) << AnimationKey( AnimationKey::LINEAR, 25 * 40000 / span, 1.0 )
		<< AnimationKey( AnimationKey::LINEAR, 1, 0.0 );

	Filter::AnimationRemap r = f.remapAnimations( 40000, length, 20000, length, 0, true );
	QCOMPARE( r.moved, 0 );
	QCOMPARE( r.merged, 0 );
	// the time is kept, the scale is the one of the new rate
	QCOMPARE( f.param->graph.keys.count(), 3 );
	QVERIFY( fabs( f.param->graph.keys[1].x * ( length - 20000 ) - 25 * 40000 ) < 1e-3 );
	QCOMPARE( f.param->graph.keys[0].x, 0.0 );
	QCOMPARE( f.param->graph.keys[2].x, 1.0 );
}



// 60 to 25 images per second: the keys go to the nearest frame, two keys on the same frame are merged.
void TestFormats::animationRemapMergesKeys()
{
	const double fd60 = 1000000.0 / 60.0, fd25 = 40000;
	const double length = 120 * fd60, span = length - fd60;
	AnimatedFilter f;
	f.param->graph.keys << AnimationKey( AnimationKey::LINEAR, 0, 0.0 )
		<< AnimationKey( AnimationKey::LINEAR, 12 * fd60 / span, 0.2 )  // 200 ms: the frame 5 of 25 images/s
		<< AnimationKey( AnimationKey::LINEAR, 13 * fd60 / span, 0.8 )  // 216 ms: the same frame
		<< AnimationKey( AnimationKey::LINEAR, 60 * fd60 / span, 0.5 )  // 1 s: the frame 25
		<< AnimationKey( AnimationKey::LINEAR, 1, 1.0 );

	// counting changes nothing
	Filter::AnimationRemap r = f.remapAnimations( fd60, length, fd25, 50 * fd25, 0, false );
	QCOMPARE( f.param->graph.keys.count(), 5 );
	QCOMPARE( r.merged, 1 );
	QVERIFY( r.moved >= 1 );

	f.remapAnimations( fd60, length, fd25, 50 * fd25, 0, true );
	QCOMPARE( f.param->graph.keys.count(), 4 );
	// the later key stays, on the frame 5
	double newSpan = 50 * fd25 - fd25;
	QVERIFY( fabs( f.param->graph.keys[1].x * newSpan - 5 * fd25 ) < 1e-3 );
	QCOMPARE( f.param->graph.keys[1].y, 0.8 );
	QVERIFY( fabs( f.param->graph.keys[2].x * newSpan - 25 * fd25 ) < 1e-3 );
}



void TestFormats::videoRotationFromMetadata()
{
	struct Case { const char *tag; int expected; };
	const Case cases[] = { { NULL, 0 }, { "90", 90 }, { "180", 180 }, { "270", 270 }, { "-90", 270 }, { "360", 0 } };
	AVFormatContext *context = avformat_alloc_context();
	for ( const Case &c : cases ) {
		AVStream *stream = avformat_new_stream( context, NULL );
		if ( c.tag )
			av_dict_set( &stream->metadata, "rotate", c.tag, 0 );
		QCOMPARE( videoRotation( stream ), c.expected );
	}
	avformat_free_context( context );
}



void TestFormats::sourceInOutPoints()
{
	Profile profile;
	profile.setStreamStartTime( 1000 );
	profile.setStreamDuration( 10e6 );
	Source *source = new Source( InputBase::FFMPEG, "video", profile );

	QVERIFY( !source->isTrimmed() );
	QCOMPARE( source->getTrimStart(), 1000.0 );
	QCOMPARE( source->getTrimLength(), 10e6 );

	source->setInPoint( 2e6 );
	source->setOutPoint( 7e6, 20000 );
	QCOMPARE( source->getTrimStart(), 2001000.0 );
	QCOMPARE( source->getTrimLength(), 5e6 );

	// the last frame is the end of the source
	source->setOutPoint( 10e6 - 1, 20000 );
	QCOMPARE( source->getTrimLength(), 8e6 );

	// a point on the other side of the second one starts a new selection
	source->setOutPoint( 7e6, 20000 );
	source->setInPoint( 8e6 );
	QCOMPARE( source->getTrimLength(), 2e6 );
	source->setOutPoint( 3e6, 20000 );
	QCOMPARE( source->getInPoint(), 0.0 );
	QCOMPARE( source->getTrimLength(), 3e6 );

	// meaningless times are ignored
	source->setInPoint( 20e6 );
	source->setOutPoint( 0, 20000 );
	QCOMPARE( source->getTrimLength(), 3e6 );

	source->clearInOutPoints();
	QVERIFY( !source->isTrimmed() );
	source->release();
}



void TestFormats::sourceOverrides()
{
	Profile file;
	file.setVideoSAR( 1.0 );
	file.setVideoColorSpace( Profile::SPC_709 );
	file.setVideoColorFullRange( false );
	Source *source = new Source( InputBase::FFMPEG, "video", file );

	Profile values;
	values.setVideoSAR( 1.5 );
	values.setVideoColorFullRange( true );
	source->setOverrides( Profile::FORCE_SAR | Profile::FORCE_RANGE, values );
	QCOMPARE( source->getProfile().getVideoSAR(), 1.5 );
	QCOMPARE( source->getProfile().getVideoColorFullRange(), true );
	// the others stay as in the file, which is remembered
	QCOMPARE( source->getProfile().getVideoColorSpace(), (int)Profile::SPC_709 );
	QCOMPARE( source->getDetectedProfile().getVideoSAR(), 1.0 );
	// kept when the file is probed again
	source->setAfter( InputBase::FFMPEG, file );
	QCOMPARE( source->getProfile().getVideoSAR(), 1.5 );
	source->setOverrides( 0, Profile() );
	QCOMPARE( source->getProfile().getVideoSAR(), 1.0 );
	QCOMPARE( source->getProfile().getVideoForced(), 0 );
	source->release();
}



void TestFormats::overridesReachTheFrames()
{
	// test.mp4: 720x576, 25 images per second, progressive
	InputFF probe;
	Profile file;
	QVERIFY( probe.probe( "test.mp4", &file ) );
	QVERIFY( !file.getVideoInterlaced() );
	Source *source = new Source( InputBase::FFMPEG, "test.mp4", file );
	Profile values = file;
	values.setVideoSAR( 1.25 );
	values.setVideoColorSpace( Profile::SPC_601_525 );
	values.setVideoColorPrimaries( Profile::PRI_601_525 );
	values.setVideoGammaCurve( Profile::GAMMA_601 );
	values.setVideoColorFullRange( !file.getVideoColorFullRange() );
	values.setVideoInterlaced( true );
	values.setVideoTopFieldFirst( false );

	// without, then with all of them, and without again
	for ( int pass = 0; pass < 3; ++pass ) {
		source->setOverrides( pass == 1 ? 63 : 0, values );
		const Profile &used = source->getProfile();
		InputFF in;
		in.setProfile( used, used );
		in.openSeekPlay( "test.mp4", used.getStreamStartTime() );
		int frames = 0;
		Frame *f;
		while ( frames < 8 && (f = in.getVideoFrame()) ) {
			const Profile &p = f->profile;
			QCOMPARE( p.getVideoSAR(), used.getVideoSAR() );
			QCOMPARE( p.getVideoColorSpace(), used.getVideoColorSpace() );
			QCOMPARE( p.getVideoColorPrimaries(), used.getVideoColorPrimaries() );
			QCOMPARE( p.getVideoGammaCurve(), used.getVideoGammaCurve() );
			QCOMPARE( p.getVideoColorFullRange(), used.getVideoColorFullRange() );
			QCOMPARE( p.getVideoInterlaced(), used.getVideoInterlaced() );
			delete f;
			++frames;
		}
		in.play( false );
		// forced interlaced, the pictures go through the deinterlacer
		QCOMPARE( frames, 8 );
	}
	source->release();
}

