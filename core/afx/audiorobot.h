#ifndef AUDIOROBOT_H
#define AUDIOROBOT_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "engine/util.h"



// Ring modulator: the voice is multiplied by a tone, which gives it a metallic, robot like sound.
// It follows the time of the sound, there is nothing to remember.
class AudioRobot : public AudioFilter
{
	Q_OBJECT
public:
	AudioRobot( QString id, QString name ) : AudioFilter( id, name ) {
		frequency = addParameter( "frequency", tr("Frequency:"), Parameter::PDOUBLE, 130.0, 10.0, 2000.0, false, " Hz" );
		mix = addParameter( "mix", tr("Level:"), Parameter::PDOUBLE, 100.0, 0.0, 100.0, true, " %" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate = f->profile.getAudioSampleRate();
		if ( samples <= 0 || rate <= 0 )
			return true;
		const float *in = (const float*)src->data();
		float *out = (float*)dst->data();
		double duration = (double)samples * MICROSECOND / rate;
		double hz = getParamValue( frequency ).toDouble(), t0 = f->pts() / MICROSECOND;
		float level = getParamValue( mix, f->pts() ).toFloat() / 100.0f;
		float step = (getParamValue( mix, f->pts() + duration ).toFloat() / 100.0f - level) / samples;
		for ( int i = 0; i < samples; ++i ) {
			float tone = (float)sin( 2.0 * M_PI * hz * (t0 + (double)i / rate) );
			float g = 1.0f - level + level * tone;
			for ( int j = 0; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j] * g;
			level += step;
		}
		return true;
	}

private:
	Parameter *frequency, *mix;
};

#endif //AUDIOROBOT_H
