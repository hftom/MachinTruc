#include <math.h>

#include <QFile>

#include "engine/parameter.h"
#include "input/rotation.h"
#include "vfx/cubelut.h"
#include "vfx/curves.h"
#include "vfx/subtitles.h"

#include "testformats.h"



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
