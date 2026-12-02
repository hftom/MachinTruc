#ifndef AUDIOCOMPRESSOR_H
#define AUDIOCOMPRESSOR_H

#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Feed forward compressor with a soft knee. Channels are linked so that the
// stereo image does not move. Levels are peak levels, in dBFS.
class AudioCompressor : public AudioFilter
{
	Q_OBJECT
public:
	AudioCompressor( QString id, QString name ) : AudioFilter( id, name ) {
		threshold = addParameter( "threshold", tr("Threshold:"), Parameter::PDOUBLE, -20.0, -60.0, 0.0, true, " dB" );
		ratio = addParameter( "ratio", tr("Ratio:"), Parameter::PDOUBLE, 3.0, 1.0, 20.0, true, " : 1" );
		attack = addParameter( "attack", tr("Attack:"), Parameter::PDOUBLE, 8.0, 0.1, 100.0, false, " ms" );
		release = addParameter( "release", tr("Release:"), Parameter::PDOUBLE, 150.0, 10.0, 1000.0, false, " ms" );
		gain = addParameter( "gain", tr("Output gain:"), Parameter::PDOUBLE, 6.0, 0.0, 30.0, true, " dB" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate = f->profile.getAudioSampleRate();
		if ( samples <= 0 || rate <= 0 )
			return true;
		float *in = (float*)src->data();
		float *out = (float*)dst->data();

		double duration = (double)samples * MICROSECOND / rate;
		State *s = states.get( f->pts(), duration );

		float t = getParamValue( threshold, f->pts() ).toFloat();
		float slope = 1.0f - 1.0f / qMax( getParamValue( ratio, f->pts() ).toFloat(), 1.0f );
		float up = expf( -1000.0f / (qMax( getParamValue( attack ).toFloat(), 0.1f ) * rate) );
		float down = expf( -1000.0f / (qMax( getParamValue( release ).toFloat(), 1.0f ) * rate) );
		float makeup = getParamValue( gain, f->pts() ).toFloat();
		float makeupStep = (getParamValue( gain, f->pts() + duration ).toFloat() - makeup) / samples;
		const float knee = 6.0f;

		float held = s->held, reduction = s->reduction;
		for ( int i = 0; i < samples; ++i ) {
			float peak = 0;
			for ( int j = 0; j < channels; ++j )
				peak = qMax( peak, fabsf( in[i * channels + j] ) );

			float over = 20.0f * log10f( peak + 1e-9f ) - t;
			float wanted = 0;
			if ( 2.0f * over >= knee )
				wanted = slope * over;
			else if ( 2.0f * over > -knee )
				wanted = slope * (over + knee / 2.0f) * (over + knee / 2.0f) / (2.0f * knee);

			// peak detector with release, then smoothed by the attack
			held = qMax( wanted, down * held + (1.0f - down) * wanted );
			reduction = up * reduction + (1.0f - up) * held;

			float g = powf( 10.0f, (makeup - reduction) / 20.0f );
			for ( int j = 0; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j] * g;
			makeup += makeupStep;
		}
		s->held = held;
		s->reduction = reduction;
		return true;
	}

private:
	struct State {
		State() : held( 0 ), reduction( 0 ) {}
		float held, reduction;
	};
	AudioStates<State> states;
	Parameter *threshold, *ratio, *attack, *release, *gain;
};

#endif //AUDIOCOMPRESSOR_H
