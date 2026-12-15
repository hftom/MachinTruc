#ifndef AUDIOGATE_H
#define AUDIOGATE_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Noise gate: what stays under the threshold, between two sentences, is lowered.
// The channels are linked so that the stereo image does not move.
class AudioGate : public AudioFilter
{
	Q_OBJECT
public:
	AudioGate( QString id, QString name ) : AudioFilter( id, name ) {
		threshold = addParameter( "threshold", tr("Threshold:"), Parameter::PDOUBLE, -45.0, -80.0, 0.0, true, " dB" );
		reduction = addParameter( "reduction", tr("Reduction:"), Parameter::PDOUBLE, 40.0, 0.0, 80.0, true, " dB" );
		attack = addParameter( "attack", tr("Attack:"), Parameter::PDOUBLE, 2.0, 0.1, 50.0, false, " ms" );
		release = addParameter( "release", tr("Release:"), Parameter::PDOUBLE, 150.0, 10.0, 1000.0, false, " ms" );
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

		float open = AudioDsp::dbToGain( getParamValue( threshold, f->pts() ).toDouble() );
		// it closes a little under the level where it opens, so that it does not flutter
		float close = open * 0.7f;
		float floorDb = -getParamValue( reduction, f->pts() ).toFloat();
		float up = AudioDsp::smoothing( getParamValue( attack ).toDouble(), rate );
		float down = AudioDsp::smoothing( getParamValue( release ).toDouble(), rate );
		float decay = AudioDsp::smoothing( 30.0, rate );

		float env = s->env, gain = s->gain;
		bool opened = s->opened;
		for ( int i = 0; i < samples; ++i ) {
			float peak = AudioDsp::peakOf( &in[i * channels], channels );
			env = qMax( peak, env * decay );
			if ( env >= open )
				opened = true;
			else if ( env < close )
				opened = false;
			// the gain moves at a steady pace in dB, whatever the reduction is
			float wanted = opened ? 0.0f : floorDb;
			float k = wanted > gain ? up : down;
			gain = k * gain + (1.0f - k) * wanted;
			float g = expf( gain * 0.115129f );
			for ( int j = 0; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j] * g;
		}
		s->env = env;
		s->gain = gain;
		s->opened = opened;
		return true;
	}

private:
	struct State {
		State() : env( 0 ), gain( 0 ), opened( true ) {}
		float env, gain; // gain in dB
		bool opened;
	};
	AudioStates<State> states;
	Parameter *threshold, *reduction, *attack, *release;
};

#endif //AUDIOGATE_H
