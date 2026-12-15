#ifndef AUDIOMETER_H
#define AUDIOMETER_H

#include <math.h>
#include <string.h>

#include <QMutex>



// ITU-R BS.1770 K weighting (high shelf then high pass), for 48 kHz
class KWeighting
{
public:
	KWeighting() { reset(); }

	void reset() { memset( z, 0, sizeof( z ) ); }

	double process( double x ) {
		double v = filter( z[0], x, 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 );
		return filter( z[1], v, 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 );
	}

private:
	// transposed direct form II
	static double filter( double *z, double x, double b0, double b1, double b2, double a1, double a2 ) {
		double y = b0 * x + z[0];
		z[0] = b1 * x - a1 * y + z[1];
		z[1] = b2 * x - a2 * y;
		return y;
	}

	double z[2][2];
};



// Sample peak and loudness (ITU-R BS.1770 / EBU R128 momentary and short-term)
// of the audio being played. Fed by the audio thread, read by the interface.
class AudioMeter
{
public:
	struct Levels {
		float peak[2];      // dBFS, highest since the previous reading
		float momentary;    // LUFS, last 400 ms
		float shortTerm;    // LUFS, last 3 s
		quint32 serial;     // changes whenever new samples have been measured
	};

	AudioMeter() : serial( 0 ) { reset(); }

	// how many of the last samples are kept for the spectrum
	enum { KEPT = 8192 };

	static float silence() { return -120.0f; }

	void reset() {
		QMutexLocker ml( &mutex );
		peak[0] = peak[1] = 0;
		for ( int j = 0; j < MAXCHANNELS; ++j )
			weighting[j].reset();
		blockSum = 0;
		blockSamples = 0;
		blockCount = 0;
		blockIndex = 0;
		ringPos = ringFilled = 0;
		ringRate = 48000;
	}

	// interleaved samples, the K weighting filters are designed for 48 kHz
	void process( const float *data, int samples, int channels, int rate ) {
		QMutexLocker ml( &mutex );
		if ( channels <= 0 || rate <= 0 )
			return;
		int measured = qMin( channels, int( MAXCHANNELS ) );
		for ( int i = 0; i < samples; ++i ) {
			for ( int j = 0; j < measured; ++j ) {
				float x = data[i * channels + j];
				if ( j < 2 )
					peak[j] = qMax( peak[j], fabsf( x ) );
				double v = weighting[j].process( x );
				blockSum += v * v;
			}
			if ( channels == 1 )
				peak[1] = peak[0];
			// the first two channels mixed in one, for the spectrum
			ring[ringPos] = channels > 1 ? 0.5f * (data[i * channels] + data[i * channels + 1]) : data[i * channels];
			ringPos = (ringPos + 1) % KEPT;
			ringFilled = qMin( ringFilled + 1, int( KEPT ) );
			// 100 ms blocks
			if ( ++blockSamples >= rate / 10 ) {
				blocks[blockIndex] = blockSum / blockSamples;
				blockIndex = (blockIndex + 1) % NBLOCKS;
				blockCount = qMin( blockCount + 1, int( NBLOCKS ) );
				blockSum = 0;
				blockSamples = 0;
			}
		}
		ringRate = rate;
		++serial;
	}

	// The last n samples played (both channels mixed in one), the older ones first, as
	// many as there are: the number of samples copied. Their rate and the serial, which
	// changes whenever new samples have been measured, are given back.
	int lastSamples( float *out, int n, int *rate, quint32 *changes ) {
		QMutexLocker ml( &mutex );
		n = qMin( qMin( n, int( KEPT ) ), ringFilled );
		for ( int i = 0; i < n; ++i )
			out[i] = ring[(ringPos - n + i + KEPT) % KEPT];
		*rate = ringRate;
		*changes = serial;
		return n;
	}

	Levels read() {
		QMutexLocker ml( &mutex );
		Levels l;
		for ( int j = 0; j < 2; ++j ) {
			l.peak[j] = peak[j] > 0 ? qMax( 20.0f * log10f( peak[j] ), silence() ) : silence();
			peak[j] = 0;
		}
		l.momentary = loudness( 4 );
		l.shortTerm = loudness( NBLOCKS );
		l.serial = serial;
		return l;
	}

private:
	enum { MAXCHANNELS = 8, NBLOCKS = 30 };

	float loudness( int n ) {
		n = qMin( n, blockCount );
		double sum = 0;
		for ( int i = 1; i <= n; ++i )
			sum += blocks[(blockIndex - i + NBLOCKS) % NBLOCKS];
		if ( !n || sum <= 0 )
			return silence();
		return qMax( (float)(-0.691 + 10.0 * log10( sum / n )), silence() );
	}

	QMutex mutex;
	float peak[2];
	KWeighting weighting[MAXCHANNELS];
	double blockSum;
	int blockSamples;
	double blocks[NBLOCKS];
	int blockCount, blockIndex;
	quint32 serial;
	float ring[KEPT];
	int ringPos, ringFilled, ringRate;
};

#endif //AUDIOMETER_H
