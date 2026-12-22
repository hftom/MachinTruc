#include <math.h>

#include "engine/timemap.h"
#include "input/varispeed.h"

#include "testtimemap.h"



namespace {
const double SECOND = 1000000;

TimeMap ramp()
{
	TimeMap map;
	map.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, 1 ) << TimeMap::Key( 10 * SECOND, 3 )
		<< TimeMap::Key( 14 * SECOND, 3 ) << TimeMap::Key( 20 * SECOND, 0.5 ) );
	return map;
}
}



void TestTimeMap::constantSpeedIsAMultiplication()
{
	// the arithmetic of a clip which has one speed: the same numbers as ever
	for ( double speed : { 0.01, 0.5, 1.0, 2.0, 3.3, 10.0 } ) {
		TimeMap map( speed );
		QVERIFY( map.isConstant() );
		QCOMPARE( map.constantSpeed(), speed );
		QCOMPARE( map.speedAt( 5 * SECOND ), speed );
		QCOMPARE( map.span( 0, 8 * SECOND ), 8 * SECOND * speed );
		QCOMPARE( map.span( 2 * SECOND, 8 * SECOND ), (8 * SECOND - 2 * SECOND) * speed );
		QCOMPARE( map.span( 8 * SECOND, 2 * SECOND ), -(6 * SECOND * speed) );
		QCOMPARE( map.timeOfSpan( 4 * SECOND ), 4 * SECOND / speed );
		QCOMPARE( map.timeOfSpan( -4 * SECOND ), -4 * SECOND / speed );
	}
}



void TestTimeMap::rampIsTheIntegralOfTheSpeed()
{
	TimeMap map = ramp();
	QVERIFY( !map.isConstant() );
	QCOMPARE( map.speedAt( 0 ), 1.0 );
	QCOMPARE( map.speedAt( 5 * SECOND ), 2.0 );
	QCOMPARE( map.speedAt( 10 * SECOND ), 3.0 );
	QCOMPARE( map.speedAt( 12 * SECOND ), 3.0 );
	QCOMPARE( map.speedAt( 17 * SECOND ), 1.75 );
	// 1 to 2 over 5 s, then 2 to 3, 3 for 4 s, 3 to 0.5 over 6 s
	QVERIFY( qAbs( map.span( 0, 5 * SECOND ) - 7.5 * SECOND ) < 1e-3 );
	QVERIFY( qAbs( map.span( 0, 10 * SECOND ) - 20 * SECOND ) < 1e-3 );
	QVERIFY( qAbs( map.span( 10 * SECOND, 14 * SECOND ) - 12 * SECOND ) < 1e-3 );
	QVERIFY( qAbs( map.span( 14 * SECOND, 20 * SECOND ) - 10.5 * SECOND ) < 1e-3 );
	QVERIFY( qAbs( map.span( 0, 20 * SECOND ) - 42.5 * SECOND ) < 1e-3 );
	// parts add up, either way
	QVERIFY( qAbs( map.span( 3 * SECOND, 16 * SECOND ) - (map.span( 3 * SECOND, 9 * SECOND ) + map.span( 9 * SECOND, 16 * SECOND )) ) < 1e-3 );
	QVERIFY( qAbs( map.span( 16 * SECOND, 3 * SECOND ) + map.span( 3 * SECOND, 16 * SECOND ) ) < 1e-3 );
}



void TestTimeMap::timeOfSpanIsTheOtherWay()
{
	TimeMap map = ramp();
	for ( double t = -3 * SECOND; t < 30 * SECOND; t += 0.37 * SECOND ) {
		double s = map.span( 0, t );
		QVERIFY2( qAbs( map.timeOfSpan( s ) - t ) < 1e-3, qPrintable( QString::number( t ) ) );
	}
	// and with a ramp which slows down to the end
	TimeMap down;
	down.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, 4 ) << TimeMap::Key( 8 * SECOND, 0.25 ) );
	for ( double t = 0; t < 12 * SECOND; t += 0.11 * SECOND )
		QVERIFY2( qAbs( down.timeOfSpan( down.span( 0, t ) ) - t ) < 1e-3, qPrintable( QString::number( t ) ) );
}



void TestTimeMap::beyondTheKeysTheSpeedStays()
{
	TimeMap map = ramp();
	QCOMPARE( map.speedAt( 30 * SECOND ), 0.5 );
	QCOMPARE( map.speedAt( -5 * SECOND ), 1.0 );
	QVERIFY( qAbs( map.span( 20 * SECOND, 30 * SECOND ) - 5 * SECOND ) < 1e-3 );
	QVERIFY( qAbs( map.span( -4 * SECOND, 0 ) - 4 * SECOND ) < 1e-3 );
	QVERIFY( qAbs( map.timeOfSpan( map.span( 0, 20 * SECOND ) + 2 * SECOND ) - 24 * SECOND ) < 1e-3 );
}



void TestTimeMap::takingOffTheHeadKeepsTheRest()
{
	// what is left plays as before: the same file for the same time of the clip
	for ( double d : { 0.0, 2.5 * SECOND, 10 * SECOND, 12 * SECOND, 19 * SECOND, 20 * SECOND, 25 * SECOND } ) {
		TimeMap map = ramp(), whole = ramp();
		map.trimHead( d );
		for ( double t = 0; t < 12 * SECOND; t += 1.3 * SECOND ) {
			QVERIFY2( qAbs( map.span( 0, t ) - whole.span( d, d + t ) ) < 1e-3, qPrintable( QString( "%1 %2" ).arg( d ).arg( t ) ) );
			QVERIFY2( qAbs( map.speedAt( t ) - whole.speedAt( d + t ) ) < 1e-9, qPrintable( QString( "%1 %2" ).arg( d ).arg( t ) ) );
		}
	}
	// everything gone but the last speed: one speed again
	TimeMap map = ramp();
	map.trimHead( 25 * SECOND );
	QVERIFY( map.isConstant() );
	QCOMPARE( map.constantSpeed(), 0.5 );
	// made longer on the head, the first speed going on
	TimeMap longer = ramp();
	longer.trimHead( -4 * SECOND );
	QCOMPARE( longer.speedAt( 2 * SECOND ), 1.0 );
	QVERIFY( qAbs( longer.span( 4 * SECOND, 8 * SECOND ) - ramp().span( 0, 4 * SECOND ) ) < 1e-3 );
	// a constant one does not change
	TimeMap one( 2 );
	one.trimHead( 3 * SECOND );
	QVERIFY( one.isConstant() );
	QCOMPARE( one.constantSpeed(), 2.0 );
}



void TestTimeMap::keysAreKeptSane()
{
	TimeMap map;
	// a single key is a speed
	map.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 5, 2 ) );
	QVERIFY( map.isConstant() );
	QCOMPARE( map.constantSpeed(), 2.0 );
	map.setKeys( QList<TimeMap::Key>() );
	QCOMPARE( map.constantSpeed(), 1.0 );
	// never stopped, nor going back; the first key is the start of the clip; no two keys at the same time
	map.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 3 * SECOND, 0 ) << TimeMap::Key( 3 * SECOND, -2 ) << TimeMap::Key( SECOND, 5 ) );
	QList<TimeMap::Key> keys = map.keyList();
	QCOMPARE( keys.count(), 3 );
	QCOMPARE( keys[0].time, 0.0 );
	for ( int i = 0; i < keys.count(); ++i ) {
		QVERIFY( keys[i].speed >= TimeMap::MINSPEED );
		if ( i )
			QVERIFY( keys[i].time > keys[i - 1].time );
	}
	QVERIFY( !isnan( map.span( 0, 10 * SECOND ) ) && map.span( 0, 10 * SECOND ) > 0 );
	QVERIFY( qAbs( map.timeOfSpan( map.span( 0, 2 * SECOND ) ) - 2 * SECOND ) < 1e-3 );
}



// a sound whose samples are their own number (over 100000), so that what is read tells where it was read
namespace {

const int RATE = 48000;

struct Ramp {
	Ramp( int n, int channels, bool float32 = true ) : pos( 0 ), count( n ), channels( channels ), float32( float32 ), chunk( 1 << 30 ), hiccups( false ) {}

	int pull( uint8_t *dst, int max ) {
		if ( hiccups && (calls++ % 3) == 0 )
			return 0;
		int n = qMin( qMin( max, count - pos ), chunk );
		for ( int i = 0; i < n; ++i ) {
			for ( int ch = 0; ch < channels; ++ch ) {
				double v = (pos + i) / 100000.0 + ch * 0.25;
				if ( float32 )
					((float*)dst)[i * channels + ch] = (float)v;
				else
					((int16_t*)dst)[i * channels + ch] = (int16_t)qRound( v * 32768.0 / 2.0 );
			}
		}
		pos += n;
		return n;
	}

	int pos, count, channels;
	bool float32;
	int chunk;
	bool hiccups;
	int calls = 0;
};

SourceTiming timingOf( const TimeMap &map, double start = 0, double length = 1e9, bool reversed = false )
{
	SourceTiming t;
	t.map = map;
	t.start = start;
	t.length = length;
	t.frame = 40000;
	t.reversed = reversed;
	return t;
}

// the samples of one channel, the sound of the file being the ramp above
QList<double> readChannel( VarispeedReader &reader, Ramp &ramp, int n, int channel = 0, int *made = NULL )
{
	std::vector<float> out( (size_t)n * ramp.channels );
	int m = reader.read( (uint8_t*)out.data(), n, [&]( uint8_t *d, int max ) { return ramp.pull( d, max ); },
		[&]() { return ramp.pos >= ramp.count; } );
	if ( made )
		*made = m;
	QList<double> list;
	for ( int i = 0; i < n; ++i )
		list << out[(size_t)i * ramp.channels + channel] * 100000.0 - channel * 25000.0;
	return list;
}

}



void TestTimeMap::soundOfAConstantSpeed()
{
	for ( double speed : { 0.5, 1.0, 2.0, 3.3 } ) {
		VarispeedReader reader;
		Ramp ramp( RATE * 10, 2 );
		reader.reset( timingOf( TimeMap( speed ) ), 0, true, RATE, 2, true );
		for ( int pass = 0; pass < 3; ++pass ) {
			QList<double> out = readChannel( reader, ramp, 1920, 0 );
			// (the start of the file has no sample before it for the curve: not what it is for)
			for ( int j = pass ? 0 : 4; j < out.count(); ++j ) {
				double expected = (pass * 1920 + j) * speed;
				QVERIFY2( qAbs( out[j] - expected ) < 0.05, qPrintable( QString( "speed %1, sample %2: %3 for %4" ).arg( speed ).arg( j ).arg( out[j] ).arg( expected ) ) );
			}
		}
	}
	// the second channel is its own
	VarispeedReader reader;
	Ramp ramp( RATE * 10, 2 );
	reader.reset( timingOf( TimeMap( 2 ) ), 0, true, RATE, 2, true );
	QList<double> out = readChannel( reader, ramp, 100, 1 );
	QVERIFY( qAbs( out[10] - 20 ) < 0.05 );
}



void TestTimeMap::soundFollowsARamp()
{
	TimeMap map = ramp();
	VarispeedReader reader;
	Ramp source( RATE * 60, 1 );
	// the clip starts at 3 s of the file at time 0: the sound goes on from there
	SourceTiming timing = timingOf( map, 0 );
	double from = 4 * SECOND;
	reader.reset( timing, from, true, RATE, 1, true );
	double t0 = map.timeOfSpan( from );
	// the samples of the file are read from where it was asked: skip what is before
	uint8_t skip[4 * 1000];
	int toSkip = qRound( from * RATE / SECOND );
	while ( toSkip > 0 ) {
		int n = source.pull( skip, qMin( toSkip, 1000 ) );
		toSkip -= n;
	}
	int j = 0;
	for ( int pass = 0; pass < 40; ++pass ) {
		QList<double> out = readChannel( reader, source, 4800 );
		for ( int i = 0; i < out.count(); ++i, ++j ) {
			double t = t0 + j * SECOND / RATE;
			double expected = qRound( from * RATE / SECOND ) + map.span( t0, t ) * RATE / SECOND;
			QVERIFY2( qAbs( out[i] - expected ) < 0.2, qPrintable( QString( "sample %1: %2 for %3" ).arg( j ).arg( out[i] ).arg( expected ) ) );
		}
	}
}



// the file is read from its end to its start, the samples which come being already turned
void TestTimeMap::soundOfAClipGoingBackward()
{
	TimeMap map = ramp();
	// the samples come in the order which they are played: the ramp goes down
	struct Down {
		int pos = 0;
		int pull( uint8_t *dst, int max ) {
			int n = qMin( max, 48000 * 50 - pos );
			for ( int i = 0; i < n; ++i )
				((float*)dst)[i] = (48000 * 50 - 1 - (pos + i)) / 100000.0f;
			pos += n;
			return n;
		}
	} down;
	// a clip playing forward, the file read backward from 50 s: what the clip uses is the 50 first seconds, the last pictures come first
	double length = 50 * SECOND;
	SourceTiming timing = timingOf( map, 0, length, true );
	VarispeedReader reader;
	reader.reset( timing, length, false, RATE, 1, true );
	std::vector<float> out( 4800 );
	double t0 = map.timeOfSpan( 0 );
	int j = 0;
	for ( int pass = 0; pass < 20; ++pass ) {
		reader.read( (uint8_t*)out.data(), 4800, [&]( uint8_t *d, int max ) { return down.pull( d, max ); }, [&]() { return false; } );
		for ( int i = 0; i < 4800; ++i, ++j ) {
			double t = t0 + j * SECOND / RATE;
			double expected = 48000 * 50 - 1 - map.span( t0, t ) * RATE / SECOND;
			QVERIFY2( qAbs( out[i] * 100000.0 - expected ) < 0.6, qPrintable( QString( "sample %1: %2 for %3" ).arg( j ).arg( out[i] * 100000.0 ).arg( expected ) ) );
		}
	}
}



void TestTimeMap::soundEndsWithTheFile()
{
	// 1 s of the file, which a clip at speed 2 goes through in half a second
	VarispeedReader reader;
	Ramp ramp( RATE, 1 );
	reader.reset( timingOf( TimeMap( 2 ) ), 0, true, RATE, 1, true );
	int made = 0;
	QList<double> out = readChannel( reader, ramp, RATE, 0, &made );
	QVERIFY2( qAbs( made - RATE / 2 ) <= 2, qPrintable( QString::number( made ) ) );
	QVERIFY( qAbs( out[made / 2] - made ) < 0.2 );
	// and silence after it
	for ( int i = made + 2; i < RATE; ++i )
		QVERIFY( out[i] == 0 );
	// nothing is left for the next one
	int again = -1;
	readChannel( reader, ramp, 100, 0, &again );
	QCOMPARE( again, 0 );
}



void TestTimeMap::soundIsTheSameWhateverComesInChunks()
{
	TimeMap map = ramp();
	auto make = [&]( int chunk, bool hiccups ) {
		VarispeedReader reader;
		Ramp ramp( RATE * 20, 2 );
		ramp.chunk = chunk;
		ramp.hiccups = hiccups;
		reader.reset( timingOf( map ), 0, true, RATE, 2, true );
		QList<double> all;
		// and asked for by pieces of other sizes
		for ( int size : { 1000, 17, 1600, 4000, 333 } )
			all << readChannel( reader, ramp, size, 1 );
		return all;
	};
	QList<double> whole = make( 1 << 30, false );
	QCOMPARE( make( 100, false ), whole );
	QCOMPARE( make( 7, true ), whole );
}



void TestTimeMap::soundOf16Bits()
{
	VarispeedReader reader;
	Ramp ramp( RATE * 10, 1, false );
	reader.reset( timingOf( TimeMap( 1.5 ) ), 0, true, RATE, 1, false );
	std::vector<int16_t> out( 2000 );
	reader.read( (uint8_t*)out.data(), 2000, [&]( uint8_t *d, int max ) { return ramp.pull( d, max ); }, [&]() { return false; } );
	for ( int i = 10; i < 2000; i += 97 ) {
		double expected = i * 1.5 / 100000.0 * 32768.0 / 2.0;
		QVERIFY2( qAbs( out[i] - expected ) < 2.0, qPrintable( QString( "%1: %2 for %3" ).arg( i ).arg( out[i] ).arg( expected ) ) );
	}
}
