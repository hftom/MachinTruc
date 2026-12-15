#ifndef AUDIODSP_H
#define AUDIODSP_H

#include <math.h>
#include <string.h>

#include <QVector>



// Small building blocks shared by the audio effects.
namespace AudioDsp {

enum { MAXCHANNELS = 8 };

// RBJ cookbook biquad, with the memory of every channel
struct Biquad
{
	Biquad() : b0( 1 ), b1( 0 ), b2( 0 ), a1( 0 ), a2( 0 ) { memset( z, 0, sizeof( z ) ); }

	void set( double nb0, double nb1, double nb2, double a0, double na1, double na2 ) {
		b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
	}
	// 12 dB per octave Butterworth
	void highPass( double freq, int rate ) {
		double w = 2.0 * M_PI * freq / rate, c = cos( w ), alpha = sin( w ) * M_SQRT1_2;
		set( (1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha );
	}
	void lowPass( double freq, int rate ) {
		double w = 2.0 * M_PI * freq / rate, c = cos( w ), alpha = sin( w ) * M_SQRT1_2;
		set( (1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha );
	}
	// constant 0 dB at the center
	void bandPass( double freq, double q, int rate ) {
		double w = 2.0 * M_PI * freq / rate, c = cos( w ), alpha = sin( w ) / (2 * q);
		set( alpha, 0, -alpha, 1 + alpha, -2 * c, 1 - alpha );
	}
	void notch( double freq, double q, int rate ) {
		double w = 2.0 * M_PI * freq / rate, c = cos( w ), alpha = sin( w ) / (2 * q);
		set( 1, -2 * c, 1, 1 + alpha, -2 * c, 1 - alpha );
	}
	// the memory is kept: the coefficients can change from a chunk to the next
	float run( float x, int channel ) {
		double y = b0 * x + z[channel][0];
		z[channel][0] = b1 * x - a1 * y + z[channel][1];
		z[channel][1] = b2 * x - a2 * y;
		return (float)y;
	}
	double b0, b1, b2, a1, a2;
	double z[MAXCHANNELS][2];
};

// a delay line of one channel
struct Delay
{
	Delay() : pos( 0 ) {}
	void resize( int n ) {
		if ( buf.size() != n ) {
			buf = QVector<float>( n, 0.0f );
			pos = 0;
		}
	}
	// the sample written d samples ago (d >= 1), linear interpolation
	float read( double d ) const {
		int n = buf.size();
		double p = pos - d;
		while ( p < 0 )
			p += n;
		int i = (int)p;
		float f = (float)(p - i);
		int j = i + 1;
		if ( i >= n ) i -= n;
		if ( j >= n ) j -= n;
		return buf[i] * (1.0f - f) + buf[j] * f;
	}
	void write( float x ) {
		buf[pos] = x;
		if ( ++pos >= buf.size() )
			pos = 0;
	}

	QVector<float> buf;
	int pos;
};

inline float dbToGain( double db ) { return (float)pow( 10.0, db / 20.0 ); }

// the level of a sample frame
inline float peakOf( const float *frame, int channels ) {
	float p = 0;
	for ( int j = 0; j < channels; ++j )
		p = qMax( p, fabsf( frame[j] ) );
	return p;
}

// time constant, in milliseconds, as a coefficient for a one pole smoother
inline float smoothing( double ms, int rate ) {
	return expf( -1000.0f / ((float)qMax( ms, 0.01 ) * rate) );
}

}

#endif //AUDIODSP_H
