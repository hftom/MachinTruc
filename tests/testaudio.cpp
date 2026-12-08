#include <math.h>
#include <string.h>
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

#include "afx/audiocrossfade.h"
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
