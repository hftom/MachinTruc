#ifndef AUDIOECHO_H
#define AUDIOECHO_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Repeats of the sound, each one softer and duller than the one before.
class AudioEcho : public AudioFilter
{
	Q_OBJECT
public:
	AudioEcho( QString id, QString name ) : AudioFilter( id, name ) {
		delay = addParameter( "delay", tr("Delay:"), Parameter::PDOUBLE, 350.0, 20.0, 2000.0, false, " ms" );
		feedback = addParameter( "feedback", tr("Repeats:"), Parameter::PDOUBLE, 35.0, 0.0, 90.0, true, " %" );
		tone = addParameter( "tone", tr("Tone:"), Parameter::PDOUBLE, 5000.0, 500.0, 20000.0, false, " Hz" );
		mix = addParameter( "mix", tr("Level:"), Parameter::PDOUBLE, 40.0, 0.0, 100.0, true, " %" );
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
		State *s = states.get( f->pts(), duration );

		int n = qMin( channels, int( AudioDsp::MAXCHANNELS ) );
		for ( int j = 0; j < n; ++j )
			s->line[j].resize( rate * 2 + 4 );
		double d = qBound( 1.0, getParamValue( delay ).toDouble() * rate / 1000.0, rate * 2.0 );
		// one pole low pass on the repeats
		float k = expf( -2.0f * (float)M_PI * qMin( getParamValue( tone ).toFloat(), rate * 0.45f ) / rate );
		float fb = getParamValue( feedback, f->pts() ).toFloat() / 100.0f;
		float level = getParamValue( mix, f->pts() ).toFloat() / 100.0f;
		float fbStep = (getParamValue( feedback, f->pts() + duration ).toFloat() / 100.0f - fb) / samples;
		float levelStep = (getParamValue( mix, f->pts() + duration ).toFloat() / 100.0f - level) / samples;

		for ( int i = 0; i < samples; ++i ) {
			for ( int j = 0; j < n; ++j ) {
				float x = in[i * channels + j];
				float echo = s->line[j].read( d );
				s->tone[j] = (1.0f - k) * echo + k * s->tone[j];
				s->line[j].write( x + fb * s->tone[j] );
				out[i * channels + j] = x + level * s->tone[j];
			}
			for ( int j = n; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j];
			fb += fbStep;
			level += levelStep;
		}
		return true;
	}

private:
	struct State {
		State() { memset( tone, 0, sizeof( tone ) ); }
		AudioDsp::Delay line[AudioDsp::MAXCHANNELS];
		float tone[AudioDsp::MAXCHANNELS];
	};
	AudioStates<State> states;
	Parameter *delay, *feedback, *tone, *mix;
};

#endif //AUDIOECHO_H
