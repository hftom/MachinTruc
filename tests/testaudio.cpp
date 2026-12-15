#include <math.h>
#include <string.h>
#include <algorithm>
#include <cmath>
#include <vector>

#include <QDataStream>
#include <QFile>

#include "afx/audiocompressor.h"
#include "afx/audiodenoise.h"
#include "afx/audioducker.h"
#include "afx/audioequalizer.h"
#include "afx/audiolimiter.h"
#include "afx/audionormalize.h"
#include "engine/audioanalysis.h"

#include "afx/audiochannels.h"
#include "afx/audiocrossfade.h"
#include "afx/audiodeesser.h"
#include "afx/audiodistortion.h"
#include "afx/audioecho.h"
#include "afx/audiogate.h"
#include "afx/audiohum.h"
#include "afx/audiomodulation.h"
#include "afx/audiopan.h"
#include "afx/audiopassfilter.h"
#include "afx/audiopeaklimiter.h"
#include "afx/audiopitch.h"
#include "afx/audioradio.h"
#include "afx/audioreverb.h"
#include "afx/audiorobot.h"
#include "afx/audiotremolo.h"
#include "engine/filtercollection.h"
#include "testaudio.h"
#include "testutil.h"



namespace {

// interleaved stereo float samples, processed by chunks of one 25 fps frame
const int RATE = 48000, CHANNELS = 2, CHUNK = 1920;
const double CHUNKTIME = CHUNK * 1000000.0 / RATE;
typedef std::vector<float> Sound;

Sound silence( double seconds )
{
	return Sound( (int)(seconds * RATE) / CHUNK * CHUNK * CHANNELS, 0 );
}

Sound sine( double db, double seconds, double hz = 997 )
{
	Sound s = silence( seconds );
	double a = pow( 10, db / 20 );
	for ( size_t i = 0; i < s.size() / CHANNELS; ++i )
		s[2 * i] = s[2 * i + 1] = a * sin( 2 * M_PI * hz * i / RATE );
	return s;
}

// white noise, always the same
Sound noise( double amplitude, double seconds, quint32 seed = 1 )
{
	Sound s = silence( seconds );
	for ( size_t i = 0; i < s.size() / CHANNELS; ++i ) {
		seed = seed * 1664525u + 1013904223u;
		s[2 * i] = s[2 * i + 1] = amplitude * ((seed >> 8) / 8388608.0 - 1.0);
	}
	return s;
}

double peakDb( const Sound &s, double from, double to )
{
	double peak = 0;
	for ( size_t i = (size_t)(from * RATE) * CHANNELS; i < (size_t)(to * RATE) * CHANNELS && i < s.size(); ++i )
		peak = fmax( peak, fabs( s[i] ) );
	return 20 * log10( peak + 1e-12 );
}

double rmsDb( const Sound &s, double from, double to )
{
	double sum = 0;
	size_t n = 0;
	for ( size_t i = (size_t)(from * RATE) * CHANNELS; i < (size_t)(to * RATE) * CHANNELS && i < s.size(); ++i, ++n )
		sum += s[i] * s[i];
	return 10 * log10( sum / n + 1e-20 );
}

double maxDifference( const Sound &a, const Sound &b )
{
	double m = 0;
	for ( size_t i = 0; i < a.size(); ++i )
		m = fmax( m, fabs( a[i] - b[i] ) );
	return m;
}

// one chunk, as the composer does
void processChunk( AudioFilter &filter, Sound &s, size_t n, double pts )
{
	Frame f;
	f.setAudioFrame( CHANNELS, RATE, 4, CHUNK, pts );
	f.profile.setAudioChannels( CHANNELS );
	f.profile.setAudioSampleRate( RATE );
	f.setAudioSamples( CHUNK );
	memcpy( f.data(), &s[n * CHUNK * CHANNELS], CHUNK * CHANNELS * sizeof(float) );
	filter.process( &f, f.getBuffer(), f.getBuffer(), NULL );
	memcpy( &s[n * CHUNK * CHANNELS], f.data(), CHUNK * CHANNELS * sizeof(float) );
}

Sound process( AudioFilter &filter, Sound s, double start = 0 )
{
	for ( size_t n = 0; n < s.size() / (CHUNK * CHANNELS); ++n )
		processChunk( filter, s, n, start + n * CHUNKTIME );
	return s;
}

Sound limit( Sound s )
{
	AudioLimiter limiter;
	for ( size_t n = 0; n < s.size() / (CHUNK * CHANNELS); ++n )
		limiter.process( &s[n * CHUNK * CHANNELS], CHUNK, CHANNELS, RATE, n * CHUNKTIME );
	return s;
}

Sound compress( const Sound &s, double start = 0 )
{
	AudioCompressor c( "AudioCompressor", "c" );
	return process( c, s, start );
}

// 16 bit stereo .wav file
bool writeWav( const QString &path, const Sound &s )
{
	QFile file( path );
	if ( !file.open( QIODevice::WriteOnly ) )
		return false;
	QDataStream out( &file );
	out.setByteOrder( QDataStream::LittleEndian );
	quint32 size = s.size() * 2;
	out.writeRawData( "RIFF", 4 );
	out << quint32( 36 + size );
	out.writeRawData( "WAVEfmt ", 8 );
	out << quint32( 16 ) << quint16( 1 ) << quint16( CHANNELS ) << quint32( RATE )
		<< quint32( RATE * CHANNELS * 2 ) << quint16( CHANNELS * 2 ) << quint16( 16 );
	out.writeRawData( "data", 4 );
	out << size;
	for ( size_t i = 0; i < s.size(); ++i )
		out << qint16( qBound( -32767L, lround( s[i] * 32767.0 ), 32767L ) );
	return true;
}

// give a filter the analysis of a file, as the sampler does
void setClip( AudioAnalyzedFilter &filter, const QString &path, double duration )
{
	AudioAnalysisCache *cache = AudioAnalysisCache::instance();
	for ( int i = 0; i < 5000 && !cache->get( path ); ++i )
		QTest::qSleep( 2 );
	filter.setClip( path, 0, duration );
}

}



void TestAudio::limiterKeepsQuietSoundUntouched()
{
	Sound s = sine( -1, 1 );
	QCOMPARE( maxDifference( s, limit( s ) ), 0.0 );
}



void TestAudio::limiterKeepsTheCeiling()
{
	Sound s = sine( 6, 1 ), quiet = sine( -12, 1 );
	s.insert( s.end(), quiet.begin(), quiet.end() );
	Sound o = limit( s );
	// -0.3 dBFS
	QVERIFY( peakDb( o, 0, 1 ) < -0.29 );
	QVERIFY( peakDb( o, 0.5, 1 ) > -0.4 );
	// and releases the gain afterwards
	QVERIFY( fabs( peakDb( o, 1.5, 1.9 ) + 12 ) < 0.1 );
}



void TestAudio::compressorFollowsItsCurve()
{
	// default settings: threshold -20 dB, ratio 3, soft knee of 6 dB, +6 dB
	foreach ( double in, QList<double>() << -40 << -30 << -20 << -14 << -8 << -2 ) {
		double over = in + 20, reduction = 0;
		if ( over >= 3 )
			reduction = over * 2 / 3;
		else if ( over > -3 )
			reduction = 2.0 / 3 * (over + 3) * (over + 3) / 12;
		double measured = peakDb( compress( sine( in, 2 ) ), 1.0, 2.0 );
		QVERIFY2( fabs( measured - (in - reduction + 6) ) < 0.6, qPrintable( QString( "input %1 dB, output %2 dB" ).arg( in ).arg( measured ) ) );
	}
}



void TestAudio::compressorStreamsAreIndependent()
{
	// one instance used for two streams, as with a clip playing in two places
	Sound a = sine( -6, 2 ), b = sine( -30, 2, 440 );
	Sound alone1 = compress( a ), alone2 = compress( b );
	AudioCompressor shared( "AudioCompressor", "c" );
	for ( size_t n = 0; n < a.size() / (CHUNK * CHANNELS); ++n ) {
		processChunk( shared, a, n, n * CHUNKTIME );
		processChunk( shared, b, n, n * CHUNKTIME );
	}
	QCOMPARE( maxDifference( a, alone1 ), 0.0 );
	QCOMPARE( maxDifference( b, alone2 ), 0.0 );
}



void TestAudio::compressorForgetsAfterSeek()
{
	Sound loud = sine( -6, 1 ), quiet = sine( -30, 1 );
	AudioCompressor c( "AudioCompressor", "c" );
	process( c, loud );
	QCOMPARE( maxDifference( process( c, quiet, 60e6 ), compress( quiet, 60e6 ) ), 0.0 );
}



void TestAudio::equalizerFlatIsTransparent()
{
	AudioEqualizer e( "AudioEqualizer", "e" );
	set( e, "lowCut", 0.0 );
	Sound s = sine( -6, 1, 500 );
	QCOMPARE( maxDifference( s, process( e, s ) ), 0.0 );
}



void TestAudio::equalizerGains()
{
	struct Case { const char *id; double value, hz, expected, tolerance; };
	const Case cases[] = {
		{ "low", 6, 30, 6, 1 }, { "low", 6, 6000, 0, 0.5 },
		{ "mid", 6, 1000, 6, 0.5 }, { "mid", 6, 30, 0, 0.5 },
		{ "high", -6, 14000, -6, 1 }, { "high", -6, 150, 0, 0.5 },
		{ "lowCut", 80, 20, -24, 8 }, { "lowCut", 80, 1000, 0, 0.5 }
	};
	for ( const Case &c : cases ) {
		AudioEqualizer e( "AudioEqualizer", "e" );
		set( e, "lowCut", 0.0 );
		set( e, c.id, c.value );
		Sound in = sine( -20, 2, c.hz );
		double gain = rmsDb( process( e, in ), 1, 2 ) - rmsDb( in, 1, 2 );
		QVERIFY2( fabs( gain - c.expected ) <= c.tolerance,
			qPrintable( QString( "%1=%2 at %3 Hz: %4 dB" ).arg( c.id ).arg( c.value ).arg( c.hz ).arg( gain ) ) );
	}
}



void TestAudio::duckerLowersUnderVoice()
{
	AudioDucker ducker( "AudioDucker", "d" );
	Sound music = sine( -10, 6, 300 ), voice = silence( 6 ), word = sine( -14, 6, 200 );
	// a voice from 1 s to 3 s, with a short pause between words
	for ( size_t i = 0; i < voice.size() / CHANNELS; ++i ) {
		double t = i / (double)RATE;
		if ( t >= 1 && t < 3 && !(t > 2 && t < 2.25) )
			voice[2 * i] = voice[2 * i + 1] = word[2 * i];
	}
	double before = rmsDb( music, 0, 1 );
	for ( size_t n = 0; n < music.size() / (CHUNK * CHANNELS); ++n )
		ducker.duck( &music[n * CHUNK * CHANNELS], &voice[n * CHUNK * CHANNELS], CHUNK, CHANNELS, RATE, n * CHUNKTIME );
	QVERIFY( fabs( rmsDb( music, 0.5, 0.9 ) - before ) < 0.1 );
	// default reduction: 12 dB, kept during the pause
	QVERIFY( fabs( rmsDb( music, 1.5, 1.9 ) - before + 12 ) < 1 );
	QVERIFY( fabs( rmsDb( music, 2.15, 2.2 ) - before + 12 ) < 1 );
	QVERIFY( fabs( rmsDb( music, 5.0, 5.9 ) - before ) < 0.5 );
}



void TestAudio::analysisMeasuresLoudness()
{
	// EBU calibration: a stereo 997 Hz sine peaking at -23 dBFS is -23 LUFS
	QVERIFY( writeWav( "calibration.wav", sine( -23, 5 ) ) );
	QSharedPointer<AnalysisData> data = AudioAnalysisCache::analyze( "calibration.wav" );
	QVERIFY( data && data->valid );
	double loudness = 0, peak = 0;
	QVERIFY( data->measure( 0, 5e6, loudness, peak ) );
	QVERIFY2( fabs( loudness + 23 ) < 0.2, qPrintable( QString::number( loudness ) ) );
	QVERIFY2( fabs( peak + 23 ) < 0.2, qPrintable( QString::number( peak ) ) );
	QVERIFY( !data->wavePeak.empty() );

	// kept on disk and read back
	QVERIFY( data->save( "calibration.data", "calibration.wav" ) );
	AnalysisData back;
	QVERIFY( back.load( "calibration.data", "calibration.wav" ) );
	QVERIFY( back.blocks == data->blocks && back.wavePeak == data->wavePeak );
}



void TestAudio::normalizeReachesTheTarget()
{
	Sound s = sine( -26, 4 );
	QVERIFY( writeWav( "normalize.wav", s ) );
	AudioNormalize normalize( "AudioNormalize", "n" );
	set( normalize, "target", -14.0 );
	setClip( normalize, "normalize.wav", 4e6 );
	double gain = rmsDb( process( normalize, s ), 1, 2 ) - rmsDb( s, 1, 2 );
	QVERIFY2( fabs( gain - 12 ) < 0.3, qPrintable( QString::number( gain ) ) );
}



void TestAudio::denoiseLowersTheNoise()
{
	// noise alone for 2 s, then a tone over the same noise
	Sound s = noise( 0.02, 6 ), tone = sine( -12, 6, 1000 );
	for ( size_t i = (size_t)(2 * RATE) * CHANNELS; i < s.size(); ++i )
		s[i] += tone[i];
	QVERIFY( writeWav( "noisy.wav", s ) );
	AudioDenoise denoise( "AudioDenoise", "d" );
	setClip( denoise, "noisy.wav", 6e6 );
	Sound o = process( denoise, s );
	double reduction = rmsDb( s, 0.5, 1.8 ) - rmsDb( o, 0.5, 1.8 );
	QVERIFY2( reduction > 8, qPrintable( QString::number( reduction ) ) );
	// the tone stays
	QVERIFY( fabs( rmsDb( o, 3, 5 ) - rmsDb( s, 3, 5 ) ) < 1 );
}



// the gains of the two sounds of a crossfade at a part of its length (0 to 1): A is a constant 1 and B is silent, then the other way
static void crossfadeGains( int law, int curve, double fraction, double &a, double &b )
{
	AudioCrossFade f( "AudioCrossFade", "c" );
	set( f, "law", law );
	set( f, "curve", curve );
	f.setPosition( 0 );
	f.setLength( 2 * MICROSECOND );
	double pts = fraction * (2 * MICROSECOND - Filter::getFrameDuration());
	double *outs[2] = { &a, &b };
	for ( int which = 0; which < 2; ++which ) {
		Frame one, zero, out;
		Frame *frames[3] = { &one, &zero, &out };
		for ( int k = 0; k < 3; ++k ) {
			frames[k]->setAudioFrame( CHANNELS, RATE, 4, CHUNK, pts );
			frames[k]->profile.setAudioChannels( CHANNELS );
			frames[k]->profile.setAudioSampleRate( RATE );
			frames[k]->setAudioSamples( CHUNK );
		}
		float *p1 = (float*)one.data();
		float *p0 = (float*)zero.data();
		for ( int i = 0; i < CHUNK * CHANNELS; ++i ) {
			p1[i] = 1.0f;
			p0[i] = 0.0f;
		}
		if ( which == 0 )
			f.process( &one, one.getBuffer(), &zero, zero.getBuffer(), out.getBuffer(), NULL );
		else
			f.process( &zero, zero.getBuffer(), &one, one.getBuffer(), out.getBuffer(), NULL );
		*outs[which] = ((float*)out.data())[0];
	}
}



void TestAudio::crossfadeLaws()
{
	double a, b;
	// by default the power is constant: the middle is not lower
	{
		AudioCrossFade usual( "AudioCrossFade", "c" );
		usual.setPosition( 0 );
		usual.setLength( 2 * MICROSECOND );
		foreach ( Parameter *p, usual.getParameters() ) {
			if ( p->id == "law" )
				QCOMPARE( p->value.toInt(), 1 );
		}
	}
	// smooth, constant amplitude, as it was: from the first sound to the second one
	crossfadeGains( 0, 0, 0, a, b );
	QVERIFY( fabs( a - 1 ) < 1e-6 && fabs( b ) < 1e-6 );
	crossfadeGains( 0, 0, 1, a, b );
	QVERIFY( fabs( a ) < 1e-3 && fabs( b - 1 ) < 1e-3 );
	crossfadeGains( 0, 0, 0.5, a, b );
	QVERIFY( fabs( a - 0.5 ) < 1e-3 && fabs( a + b - 1 ) < 1e-6 );
	// the curve: straight, or smooth, a quarter of the way
	crossfadeGains( 0, 1, 0.25, a, b );
	QVERIFY( fabs( a - 0.75 ) < 1e-3 );
	crossfadeGains( 0, 0, 0.25, a, b );
	QVERIFY( fabs( a - (1 - (1 - cos( M_PI / 4 )) / 2) ) < 1e-3 );
	// slow start: the first sound hardly goes down at first, slow end: it goes down fast
	crossfadeGains( 0, 2, 0.25, a, b );
	double slowStart = a;
	crossfadeGains( 0, 3, 0.25, a, b );
	QVERIFY( slowStart > 0.75 && a < 0.75 );
	// constant power: no dip of the middle
	for ( double x : { 0.0, 0.2, 0.5, 0.8, 1.0 } ) {
		crossfadeGains( 1, 1, x, a, b );
		QVERIFY2( fabs( a * a + b * b - 1 ) < 1e-3, qPrintable( QString::number( x ) ) );
	}
	crossfadeGains( 1, 1, 0.5, a, b );
	QVERIFY( fabs( a - sqrt( 0.5 ) ) < 1e-3 );
}



namespace {

// the gain of a filter on a sine, between two instants of the output
double gainAt( AudioFilter &filter, double hz, double db = -20, double from = 0.5, double to = 1.5 )
{
	Sound in = sine( db, 2, hz );
	return rmsDb( process( filter, in ), from, to ) - rmsDb( in, from, to );
}

// the number of times a sound goes up through zero, per second, in its left channel
double frequencyOf( const Sound &s, double from, double to )
{
	int crossings = 0;
	for ( size_t i = (size_t)(from * RATE) + 1; i < (size_t)(to * RATE); ++i ) {
		if ( s[2 * (i - 1)] < 0 && s[2 * i] >= 0 )
			++crossings;
	}
	return crossings / (to - from);
}

}



void TestAudio::gateLowersWhatIsUnderTheThreshold()
{
	AudioGate g( "AudioGate", "g" );
	// 2 s of quiet noise, then a loud sound
	Sound s = noise( 0.001, 4 ), tone = sine( -10, 4, 400 );
	for ( size_t i = s.size() / 2; i < s.size(); ++i )
		s[i] = tone[i];
	Sound out = process( g, s );
	QVERIFY( fabs( rmsDb( out, 0.5, 1.9 ) - rmsDb( s, 0.5, 1.9 ) + 40 ) < 1 );
	QVERIFY( fabs( rmsDb( out, 2.5, 3.9 ) - rmsDb( s, 2.5, 3.9 ) ) < 0.2 );
	// and it closes again
	AudioGate g2( "AudioGate", "g" );
	Sound back = tone;
	Sound quiet = noise( 0.001, 4 );
	for ( size_t i = back.size() / 2; i < back.size(); ++i )
		back[i] = quiet[i];
	QVERIFY( rmsDb( process( g2, back ), 3.0, 3.9 ) < rmsDb( back, 3.0, 3.9 ) - 30 );
}



void TestAudio::passFilterCuts()
{
	struct Case { double low, high, hz, expected, tolerance; };
	const Case cases[] = {
		{ 200, 20000, 30, -30, 12 }, { 200, 20000, 1000, 0, 0.5 },
		{ 0, 4000, 14000, -20, 8 }, { 0, 4000, 1000, 0, 0.5 }
	};
	for ( const Case &c : cases ) {
		AudioPassFilter f( "AudioPassFilter", "f" );
		set( f, "lowCut", c.low );
		set( f, "highCut", c.high );
		double gain = gainAt( f, c.hz );
		QVERIFY2( fabs( gain - c.expected ) <= c.tolerance, qPrintable( QString( "%1 Hz: %2 dB" ).arg( c.hz ).arg( gain ) ) );
	}
	// the steeper slope cuts more
	AudioPassFilter soft( "AudioPassFilter", "f" ), steep( "AudioPassFilter", "f" );
	set( steep, "slope", 1 );
	QVERIFY( gainAt( steep, 50 ) < gainAt( soft, 50 ) - 6 );
}



void TestAudio::humIsRemoved()
{
	for ( int mains = 0; mains < 2; ++mains ) {
		AudioHum h( "AudioHum", "h" );
		set( h, "mains", mains );
		double hz = mains ? 60 : 50;
		QVERIFY( gainAt( h, hz ) < -30 );
		AudioHum h2( "AudioHum", "h" );
		set( h2, "mains", mains );
		QVERIFY( gainAt( h2, hz * 3 ) < -30 );
		AudioHum h3( "AudioHum", "h" );
		set( h3, "mains", mains );
		QVERIFY( fabs( gainAt( h3, 1000 ) ) < 0.3 );
	}
}



void TestAudio::deEsserLowersOnlyTheHighs()
{
	AudioDeEsser d( "AudioDeEsser", "d" );
	// 6 kHz at -20 dB is 10 dB over the threshold: lowered by 7.5 dB
	double high = gainAt( d, 6000 );
	QVERIFY2( high < -5 && high > -10, qPrintable( QString::number( high ) ) );
	AudioDeEsser d2( "AudioDeEsser", "d" );
	QVERIFY( fabs( gainAt( d2, 500, -10 ) ) < 0.3 );
	// nothing under the threshold
	AudioDeEsser d3( "AudioDeEsser", "d" );
	QVERIFY( fabs( gainAt( d3, 6000, -50 ) ) < 0.3 );
}



void TestAudio::panAndChannels()
{
	Sound s = sine( -10, 1, 500 );
	AudioPan right( "AudioPan", "p" );
	set( right, "pan", 100.0 );
	Sound out = process( right, s );
	QVERIFY( peakDb( out, 0, 1 ) > -10.1 );
	bool leftSilent = true;
	for ( size_t i = 0; i < out.size(); i += 2 )
		leftSilent = leftSilent && out[i] == 0;
	QVERIFY( leftSilent );
	AudioPan centered( "AudioPan", "p" );
	QCOMPARE( maxDifference( s, process( centered, s ) ), 0.0 );
	// no width: the same thing on both sides
	AudioPan narrow( "AudioPan", "p" );
	set( narrow, "width", 0.0 );
	Sound left = s;
	for ( size_t i = 0; i < left.size(); i += 2 )
		left[i + 1] *= 0.5f;
	Sound mono = process( narrow, left );
	for ( size_t i = 0; i < mono.size(); i += 2 )
		QVERIFY( mono[i] == mono[i + 1] );

	Sound lr = silence( 1 );
	for ( size_t i = 0; i < lr.size(); i += 2 ) {
		lr[i] = 0.5f;
		lr[i + 1] = -0.25f;
	}
	const struct { int mode; float l, r; } modes[] = { { 0, 0.125f, 0.125f }, { 1, 0.5f, 0.5f }, { 2, -0.25f, -0.25f }, { 3, -0.25f, 0.5f }, { 4, 0.5f, 0.25f } };
	for ( const auto &m : modes ) {
		AudioChannels c( "AudioChannels", "c" );
		set( c, "mode", m.mode );
		Sound o = process( c, lr );
		QVERIFY2( o[100] == m.l && o[101] == m.r, qPrintable( QString::number( m.mode ) ) );
	}
}



void TestAudio::echoRepeats()
{
	AudioEcho e( "AudioEcho", "e" );
	set( e, "delay", 100.0 );
	set( e, "feedback", 50.0 );
	set( e, "tone", 20000.0 );
	set( e, "mix", 100.0 );
	Sound s = silence( 1 );
	s[2 * 4800] = 1.0f;
	Sound out = process( e, s );
	// the sound itself, then a repeat every 100 ms, half as loud
	QCOMPARE( out[2 * 4800], 1.0f );
	double first = 0, second = 0;
	for ( int i = 9600 - 4; i < 9600 + 5; ++i )
		first = fmax( first, fabs( out[2 * i] ) );
	for ( int i = 14400 - 6; i < 14400 + 7; ++i )
		second = fmax( second, fabs( out[2 * i] ) );
	QVERIFY2( first > 0.3, qPrintable( QString::number( first ) ) );
	QVERIFY2( fabs( second / first - 0.5 ) < 0.15, qPrintable( QString::number( second / first ) ) );
	// and nothing between
	QVERIFY( fabs( out[2 * 12000] ) < 1e-6 );
	AudioEcho dry( "AudioEcho", "e" );
	set( dry, "mix", 0.0 );
	QCOMPARE( maxDifference( s, process( dry, s ) ), 0.0 );
}



void TestAudio::reverbHasATail()
{
	AudioReverb r( "AudioReverb", "r" );
	set( r, "mix", 100.0 );
	Sound s = silence( 4 );
	s[2 * 4800] = 0.5f;
	Sound out = process( r, s );
	// a tail, which is gone in the end
	double early = rmsDb( out, 0.3, 0.6 ), late = rmsDb( out, 3.0, 3.9 );
	QVERIFY2( early > -70, qPrintable( QString::number( early ) ) );
	QVERIFY2( late < early - 25, qPrintable( QString::number( late ) ) );
	// a bigger room goes on longer
	AudioReverb big( "AudioReverb", "r" );
	set( big, "mix", 100.0 );
	set( big, "room", 100.0 );
	QVERIFY( rmsDb( process( big, s ), 1.5, 2.5 ) > rmsDb( out, 1.5, 2.5 ) + 3 );
	// as loud as the sound it is made of
	AudioReverb level( "AudioReverb", "r" );
	set( level, "mix", 100.0 );
	Sound n = noise( 0.1, 3 );
	double gain = rmsDb( process( level, n ), 1, 3 ) - rmsDb( n, 1, 3 );
	QVERIFY2( fabs( gain ) < 3, qPrintable( QString::number( gain ) ) );
	AudioReverb dry( "AudioReverb", "r" );
	set( dry, "mix", 0.0 );
	QCOMPARE( maxDifference( s, process( dry, s ) ), 0.0 );
}



void TestAudio::modulationEffects()
{
	for ( int mode = 0; mode < 4; ++mode ) {
		AudioModulation m( "AudioModulation", "m" );
		set( m, "mode", mode );
		set( m, "mix", 100.0 );
		Sound s = sine( -10, 3, 1000 );
		Sound out = process( m, s );
		double gain = rmsDb( out, 1, 3 ) - rmsDb( s, 1, 3 );
		// a flanger has deep notches, more than the others
		QVERIFY2( fabs( gain ) < 6 && out != s, qPrintable( QString( "%1: %2" ).arg( mode ).arg( gain ) ) );
		// without the effect
		AudioModulation off( "AudioModulation", "m" );
		set( off, "mode", mode );
		set( off, "mix", 0.0 );
		if ( mode != 3 )
			QVERIFY( maxDifference( s, process( off, s ) ) < 1e-6 );
	}
	// the vibrato moves the pitch around
	AudioModulation v( "AudioModulation", "v" );
	set( v, "mode", 3 );
	set( v, "depth", 100.0 );
	Sound out = process( v, sine( -10, 3, 1000 ) );
	double lo = 1e9, hi = 0;
	for ( double t = 0.5; t < 2.5; t += 0.05 ) {
		double hz = frequencyOf( out, t, t + 0.05 );
		lo = fmin( lo, hz );
		hi = fmax( hi, hz );
	}
	QVERIFY2( hi - lo > 40, qPrintable( QString( "%1 %2" ).arg( lo ).arg( hi ) ) );
}



void TestAudio::distortionTypes()
{
	Sound s = sine( -20, 1, 300 );
	AudioDistortion soft( "AudioDistortion", "d" );
	set( soft, "drive", 24.0 );
	set( soft, "level", 0.0 );
	Sound out = process( soft, s );
	// flattened: much louder than the input and held under the full scale
	QVERIFY( rmsDb( out, 0.2, 0.9 ) > rmsDb( s, 0.2, 0.9 ) + 10 );
	QVERIFY( peakDb( out, 0, 1 ) <= 0.001 );

	AudioDistortion hard( "AudioDistortion", "d" );
	set( hard, "mode", 1 );
	set( hard, "drive", 24.0 );
	set( hard, "level", -6.0 );
	QVERIFY( fabs( peakDb( process( hard, s ), 0, 1 ) + 6 ) < 0.1 );

	// few bits, few values
	AudioDistortion crush( "AudioDistortion", "d" );
	set( crush, "mode", 2 );
	set( crush, "drive", 0.0 );
	set( crush, "bits", 3 );
	set( crush, "reduction", 1 );
	set( crush, "level", 0.0 );
	Sound loud = sine( -3, 1, 300 ), c = process( crush, loud );
	std::vector<float> values;
	for ( size_t i = 0; i < c.size(); i += 2 ) {
		if ( std::find( values.begin(), values.end(), c[i] ) == values.end() )
			values.push_back( c[i] );
	}
	QVERIFY2( values.size() <= 7, qPrintable( QString::number( values.size() ) ) );
	// the sample rate divider holds the values
	AudioDistortion hold( "AudioDistortion", "d" );
	set( hold, "mode", 2 );
	set( hold, "drive", 0.0 );
	set( hold, "bits", 16 );
	set( hold, "reduction", 8 );
	set( hold, "level", 0.0 );
	Sound h = process( hold, loud );
	for ( size_t i = 8; i < 800; i += 8 ) {
		for ( size_t k = 1; k < 8; ++k )
			QCOMPARE( h[2 * (i + k)], h[2 * i] );
	}
}



void TestAudio::tremoloRobotAndRadio()
{
	// one cycle per second: silent at 0.75 s, untouched at 0.25 s
	AudioTremolo t( "AudioTremolo", "t" );
	set( t, "rate", 1.0 );
	set( t, "depth", 100.0 );
	Sound s = sine( -10, 2, 1000 ), out = process( t, s );
	QVERIFY( rmsDb( out, 0.74, 0.76 ) < rmsDb( s, 0.74, 0.76 ) - 25 );
	QVERIFY( fabs( rmsDb( out, 0.24, 0.26 ) - rmsDb( s, 0.24, 0.26 ) ) < 0.5 );
	AudioTremolo none( "AudioTremolo", "t" );
	set( none, "depth", 0.0 );
	QCOMPARE( maxDifference( s, process( none, s ) ), 0.0 );

	// a tone multiplied by a tone: half the power
	AudioRobot robot( "AudioRobot", "r" );
	set( robot, "frequency", 100.0 );
	Sound n = noise( 0.2, 2 );
	QVERIFY( fabs( rmsDb( process( robot, n ), 0.5, 1.5 ) - rmsDb( n, 0.5, 1.5 ) + 3 ) < 0.6 );
	AudioRobot off( "AudioRobot", "r" );
	set( off, "mix", 0.0 );
	QCOMPARE( maxDifference( n, process( off, n ) ), 0.0 );

	// the band of a telephone
	AudioRadio phone( "AudioRadio", "p" );
	set( phone, "distortion", 0.0 );
	QVERIFY( fabs( gainAt( phone, 1000 ) ) < 3.5 );
	AudioRadio low( "AudioRadio", "p" );
	QVERIFY( gainAt( low, 50 ) < -25 );
	AudioRadio high( "AudioRadio", "p" );
	QVERIFY( gainAt( high, 12000 ) < -25 );
}



void TestAudio::pitchIsShifted()
{
	const struct { double semitones, expected; } cases[] = { { 12, 880 }, { -12, 220 }, { 7, 659.3 }, { -5, 329.6 } };
	for ( const auto &c : cases ) {
		AudioPitch p( "AudioPitch", "p" );
		set( p, "semitones", c.semitones );
		Sound out = process( p, sine( -10, 3, 440 ) );
		double hz = frequencyOf( out, 1, 2 );
		QVERIFY2( fabs( hz - c.expected ) < c.expected * 0.04, qPrintable( QString( "%1: %2 Hz" ).arg( c.semitones ).arg( hz ) ) );
		QVERIFY2( fabs( rmsDb( out, 1, 2 ) - rmsDb( sine( -10, 3, 440 ), 1, 2 ) ) < 1.5, qPrintable( QString::number( c.semitones ) ) );
	}
	// the same sound, only late
	AudioPitch same( "AudioPitch", "p" );
	set( same, "semitones", 0.0 );
	Sound s = noise( 0.2, 2 );
	QVERIFY( fabs( rmsDb( process( same, s ), 0.5, 1.5 ) - rmsDb( s, 0.5, 1.5 ) ) < 0.5 );
}



void TestAudio::peakLimiterKeepsTheCeiling()
{
	AudioPeakLimiter l( "AudioPeakLimiter", "l" );
	set( l, "gain", 12.0 );
	set( l, "ceiling", -6.0 );
	Sound out = process( l, sine( -3, 2, 300 ) );
	QVERIFY2( peakDb( out, 0.3, 2 ) <= -5.99, qPrintable( QString::number( peakDb( out, 0.3, 2 ) ) ) );
	QVERIFY( peakDb( out, 0.3, 2 ) > -6.5 );
	// below the ceiling, nothing is touched
	AudioPeakLimiter quiet( "AudioPeakLimiter", "l" );
	Sound s = sine( -20, 1, 300 );
	QCOMPARE( maxDifference( s, process( quiet, s ) ), 0.0 );
}



// every new effect on mono, stereo and surround sounds: no crash, no garbage
void TestAudio::everyEffectHandlesEveryLayout()
{
	const char *ids[] = { "AudioGate", "AudioPassFilter", "AudioHum", "AudioDeEsser", "AudioPeakLimiter", "AudioPan", "AudioChannels",
		"AudioEcho", "AudioReverb", "AudioModulation", "AudioDistortion", "AudioTremolo", "AudioRobot", "AudioRadio", "AudioPitch" };
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	for ( const char *id : ids ) {
		for ( int channels : { 1, 2, 6 } ) {
			QSharedPointer<Filter> f = fc->createAudioFilter( id );
			QVERIFY2( !f.isNull(), id );
			AudioFilter *filter = static_cast<AudioFilter*>( f.data() );
			Sound s = noise( 0.5, 1 );
			for ( size_t n = 0; n < 25; ++n ) {
				Frame frame;
				frame.setAudioFrame( channels, RATE, 4, CHUNK, n * CHUNKTIME );
				frame.profile.setAudioChannels( channels );
				frame.profile.setAudioSampleRate( RATE );
				frame.setAudioSamples( CHUNK );
				float *data = (float*)frame.data();
				for ( int i = 0; i < CHUNK * channels; ++i )
					data[i] = s[(n * CHUNK * 2 + i) % s.size()];
				filter->process( &frame, frame.getBuffer(), frame.getBuffer(), NULL );
				for ( int i = 0; i < CHUNK * channels; ++i )
					QVERIFY2( std::isfinite( data[i] ) && fabs( data[i] ) < 20, qPrintable( QString( "%1, %2 channels" ).arg( id ).arg( channels ) ) );
			}
		}
	}
}
