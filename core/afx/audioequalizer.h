#ifndef AUDIOEQUALIZER_H
#define AUDIOEQUALIZER_H

#include <math.h>
#include <string.h>

#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Low cut, low shelf, mid peak and high shelf (RBJ cookbook biquads).
class AudioEqualizer : public AudioFilter
{
	Q_OBJECT
public:
	AudioEqualizer( QString id, QString name ) : AudioFilter( id, name ) {
		lowCut = addParameter( "lowCut", tr("Low cut:"), Parameter::PDOUBLE, 80.0, 0.0, 300.0, false, " Hz" );
		low = addParameter( "low", tr("Bass:"), Parameter::PDOUBLE, 0.0, -15.0, 15.0, true, " dB" );
		mid = addParameter( "mid", tr("Mid:"), Parameter::PDOUBLE, 0.0, -15.0, 15.0, true, " dB" );
		midFreq = addParameter( "midFreq", tr("Mid frequency:"), Parameter::PDOUBLE, 1000.0, 200.0, 5000.0, false, " Hz" );
		high = addParameter( "high", tr("Treble:"), Parameter::PDOUBLE, 0.0, -15.0, 15.0, true, " dB" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate = f->profile.getAudioSampleRate();
		float *in = (float*)src->data();
		float *out = (float*)dst->data();
		if ( in != out )
			memcpy( out, in, samples * channels * sizeof(float) );
		if ( samples <= 0 || rate <= 0 )
			return true;

		State *s = states.get( f->pts(), (double)samples * MICROSECOND / rate );

		Biquad band[NBANDS];
		double cut = getParamValue( lowCut ).toDouble();
		if ( cut >= 10.0 )
			band[0].highPass( cut, rate );
		band[1].shelf( 150.0, getParamValue( low, f->pts() ).toDouble(), rate, false );
		band[2].peak( getParamValue( midFreq ).toDouble(), getParamValue( mid, f->pts() ).toDouble(), 1.0, rate );
		band[3].shelf( 6000.0, getParamValue( high, f->pts() ).toDouble(), rate, true );

		int n = qMin( channels, int( MAXCHANNELS ) );
		for ( int b = 0; b < NBANDS; ++b ) {
			if ( band[b].isFlat() )
				continue;
			for ( int j = 0; j < n; ++j ) {
				double z1 = s->z[b][j][0], z2 = s->z[b][j][1];
				for ( int i = 0; i < samples; ++i ) {
					double x = out[i * channels + j];
					double y = band[b].b0 * x + z1;
					z1 = band[b].b1 * x - band[b].a1 * y + z2;
					z2 = band[b].b2 * x - band[b].a2 * y;
					out[i * channels + j] = y;
				}
				s->z[b][j][0] = z1;
				s->z[b][j][1] = z2;
			}
		}
		return true;
	}

private:
	enum { NBANDS = 4, MAXCHANNELS = 8 };

	struct Biquad {
		Biquad() : b0( 1 ), b1( 0 ), b2( 0 ), a1( 0 ), a2( 0 ) {}

		bool isFlat() const { return b0 == 1 && b1 == a1 && b2 == a2; }

		void set( double nb0, double nb1, double nb2, double a0, double na1, double na2 ) {
			b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
		}

		// 12 dB per octave Butterworth
		void highPass( double freq, int rate ) {
			double w = 2.0 * M_PI * freq / rate, c = cos( w ), alpha = sin( w ) * M_SQRT1_2;
			set( (1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha );
		}

		void peak( double freq, double db, double q, int rate ) {
			if ( db == 0 )
				return;
			double w = 2.0 * M_PI * freq / rate, c = cos( w ), alpha = sin( w ) / (2 * q);
			double a = pow( 10.0, db / 40.0 );
			set( 1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a );
		}

		void shelf( double freq, double db, int rate, bool highShelf ) {
			if ( db == 0 )
				return;
			double w = 2.0 * M_PI * freq / rate, c = cos( w ), a = pow( 10.0, db / 40.0 );
			double k = 2.0 * sqrt( a ) * sin( w ) * M_SQRT1_2;
			// the low shelf is the high shelf mirrored
			double m = highShelf ? 1.0 : -1.0;
			set( a * ((a + 1) + m * (a - 1) * c + k), -2 * m * a * ((a - 1) + m * (a + 1) * c), a * ((a + 1) + m * (a - 1) * c - k),
				(a + 1) - m * (a - 1) * c + k, 2 * m * ((a - 1) - m * (a + 1) * c), (a + 1) - m * (a - 1) * c - k );
		}

		double b0, b1, b2, a1, a2;
	};

	struct State {
		State() { memset( z, 0, sizeof( z ) ); }
		double z[NBANDS][MAXCHANNELS][2];
	};

	AudioStates<State> states;
	Parameter *lowCut, *low, *mid, *midFreq, *high;
};

#endif //AUDIOEQUALIZER_H
