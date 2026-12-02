#ifndef AUDIODENOISE_H
#define AUDIODENOISE_H

#include <math.h>
#include <string.h>
#include <vector>

#include "afx/audioanalyzedfilter.h"
#include "afx/audiostate.h"
#include "afx/spectrum.h"
#include "engine/util.h"



// Spectral noise reduction using the noise profile measured on the clip:
// Wiener gain with decision directed estimation of the signal to noise ratio.
// Delays the sound by Spectrum::SIZE samples (21 ms).
class AudioDenoise : public AudioAnalyzedFilter
{
	Q_OBJECT
public:
	AudioDenoise( QString id, QString name ) : AudioAnalyzedFilter( id, name ) {
		addParameter( "analysis", tr("Noise:"), Parameter::PANALYSIS, "", "", "", false );
		amount = addParameter( "amount", tr("Reduction:"), Parameter::PDOUBLE, 15.0, 0.0, 40.0, false, " dB" );
		strength = addParameter( "strength", tr("Sensitivity:"), Parameter::PDOUBLE, 1.5, 0.5, 4.0, false );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate = f->profile.getAudioSampleRate();
		float *in = (float*)src->data();
		float *out = (float*)dst->data();

		if ( !data || data->noise.empty() || samples <= 0 || rate <= 0 || channels <= 0 || channels > MAXCHANNELS ) {
			if ( in != out )
				memcpy( out, in, samples * channels * sizeof(float) );
			return true;
		}

		State *st = states.get( f->pts(), (double)samples * MICROSECOND / rate );
		st->prepare( channels );

		float floorGain = pow( 10.0, -getParamValue( amount ).toDouble() / 20.0 );
		float over = getParamValue( strength ).toDouble();

		for ( int i = 0; i < samples; ++i ) {
			for ( int j = 0; j < channels; ++j ) {
				float x = in[i * channels + j];
				st->input[j * Spectrum::SIZE + Spectrum::SIZE - Spectrum::HOP + st->filled] = x;
				out[i * channels + j] = st->ready[j * Spectrum::HOP + st->filled];
			}
			if ( ++st->filled == Spectrum::HOP ) {
				frame( *st, channels, floorGain, over );
				st->filled = 0;
			}
		}
		return true;
	}

private:
	enum { MAXCHANNELS = 8 };

	struct State {
		State() : filled( 0 ) {}
		void prepare( int channels ) {
			if ( (int)input.size() != channels * Spectrum::SIZE ) {
				input.assign( channels * Spectrum::SIZE, 0 );
				overlap.assign( channels * Spectrum::SIZE, 0 );
				ready.assign( channels * Spectrum::HOP, 0 );
				clean.assign( Spectrum::BINS, 0 );
				filled = 0;
			}
		}
		std::vector<float> input, overlap, ready, clean;
		int filled;
	};

	void frame( State &st, int channels, float floorGain, float over ) {
		const int size = Spectrum::SIZE, hop = Spectrum::HOP;
		std::vector<Spectrum::Complex> x( channels * size );
		float power[Spectrum::BINS];
		memset( power, 0, sizeof( power ) );
		for ( int j = 0; j < channels; ++j ) {
			Spectrum::Complex *c = &x[j * size];
			for ( int i = 0; i < size; ++i )
				c[i] = st.input[j * size + i] * Spectrum::window( i );
			Spectrum::fft( c, false );
			for ( int k = 0; k < Spectrum::BINS; ++k )
				power[k] += std::norm( c[k] ) / channels;
		}

		// the same gain for all channels
		float gain[Spectrum::BINS], smooth[Spectrum::BINS];
		for ( int k = 0; k < Spectrum::BINS; ++k ) {
			float n = data->noise[k] * over + 1e-20f;
			float snr = 0.98f * st.clean[k] / n + 0.02f * qMax( power[k] / n - 1.0f, 0.0f );
			gain[k] = qMax( snr / (1.0f + snr), floorGain );
			st.clean[k] = gain[k] * gain[k] * power[k];
		}
		// smoothing over frequencies avoids isolated warbling tones
		for ( int k = 0; k < Spectrum::BINS; ++k )
			smooth[k] = 0.25f * gain[qMax( k - 1, 0 )] + 0.5f * gain[k] + 0.25f * gain[qMin( k + 1, Spectrum::BINS - 1 )];

		for ( int j = 0; j < channels; ++j ) {
			Spectrum::Complex *c = &x[j * size];
			for ( int k = 0; k < size; ++k )
				c[k] *= smooth[k < Spectrum::BINS ? k : size - k];
			Spectrum::fft( c, true );
			float *o = &st.overlap[j * size];
			// four overlapping Hann windows add up to 2
			for ( int i = 0; i < size; ++i )
				o[i] += c[i].real() * Spectrum::window( i ) * (0.5f / size);
			memcpy( &st.ready[j * hop], o, hop * sizeof(float) );
			memmove( o, o + hop, (size - hop) * sizeof(float) );
			memset( o + size - hop, 0, hop * sizeof(float) );
			float *in = &st.input[j * size];
			memmove( in, in + hop, (size - hop) * sizeof(float) );
		}
	}

	AudioStates<State> states;
	Parameter *amount, *strength;
};

#endif //AUDIODENOISE_H
