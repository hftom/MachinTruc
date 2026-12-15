#ifndef AUDIODEESSER_H
#define AUDIODEESSER_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Lowers the sibilants ("s", "ch") of a voice: only the band around the frequency is compressed,
// when it gets louder than the threshold.
class AudioDeEsser : public AudioFilter
{
	Q_OBJECT
public:
	AudioDeEsser( QString id, QString name ) : AudioFilter( id, name ) {
		frequency = addParameter( "frequency", tr("Frequency:"), Parameter::PDOUBLE, 6000.0, 3000.0, 10000.0, false, " Hz" );
		threshold = addParameter( "threshold", tr("Threshold:"), Parameter::PDOUBLE, -30.0, -60.0, 0.0, true, " dB" );
		amount = addParameter( "amount", tr("Strength:"), Parameter::PDOUBLE, 8.0, 0.0, 20.0, true, " dB" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate = f->profile.getAudioSampleRate();
		if ( samples <= 0 || rate <= 0 )
			return true;
		const float *in = (const float*)src->data();
		float *out = (float*)dst->data();
		State *s = states.get( f->pts(), (double)samples * MICROSECOND / rate );

		double freq = qMin( getParamValue( frequency ).toDouble(), rate * 0.45 );
		s->band.bandPass( freq, 0.8, rate );
		float t = getParamValue( threshold, f->pts() ).toFloat();
		float maxReduction = getParamValue( amount, f->pts() ).toFloat();
		float up = AudioDsp::smoothing( 1.0, rate ), down = AudioDsp::smoothing( 40.0, rate );
		float decay = AudioDsp::smoothing( 15.0, rate );
		int n = qMin( channels, int( AudioDsp::MAXCHANNELS ) );

		float env = s->env, reduction = s->reduction;
		float high[AudioDsp::MAXCHANNELS];
		for ( int i = 0; i < samples; ++i ) {
			float peak = 0;
			for ( int j = 0; j < n; ++j ) {
				high[j] = s->band.run( in[i * channels + j], j );
				peak = qMax( peak, fabsf( high[j] ) );
			}
			env = qMax( peak, env * decay );
			float over = 20.0f * log10f( env + 1e-9f ) - t;
			float wanted = qBound( 0.0f, over * 0.75f, maxReduction );
			float k = wanted > reduction ? up : down;
			reduction = k * reduction + (1.0f - k) * wanted;
			// the band goes down alone: added to the sound, in opposition when it is lowered
			float g = expf( -reduction * 0.115129f ) - 1.0f;
			for ( int j = 0; j < n; ++j )
				out[i * channels + j] = in[i * channels + j] + high[j] * g;
			for ( int j = n; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j];
		}
		s->env = env;
		s->reduction = reduction;
		return true;
	}

private:
	struct State {
		State() : env( 0 ), reduction( 0 ) {}
		AudioDsp::Biquad band;
		float env, reduction;
	};
	AudioStates<State> states;
	Parameter *frequency, *threshold, *amount;
};

#endif //AUDIODEESSER_H
