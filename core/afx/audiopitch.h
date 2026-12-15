#ifndef AUDIOPITCH_H
#define AUDIOPITCH_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Changes the pitch without changing the duration. Two taps read a delay line at a speed different from the one it is written at;
// each one fades out when its delay comes back to the start, while the other one, half a window apart, fades in.
// The position of the taps follows the time of the sound, there is nothing to remember about it.
class AudioPitch : public AudioFilter
{
	Q_OBJECT
public:
	AudioPitch( QString id, QString name ) : AudioFilter( id, name ) {
		semitones = addParameter( "semitones", tr("Pitch:"), Parameter::PDOUBLE, 3.0, -12.0, 12.0, false, " st" );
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

		int n = qMin( channels, int( AudioDsp::MAXCHANNELS ) );
		double window = 0.06 * rate;
		for ( int j = 0; j < n; ++j )
			s->line[j].resize( (int)window + 8 );
		double st = getParamValue( semitones ).toDouble();
		double ratio = pow( 2.0, st / 12.0 ), t0 = f->pts() / MICROSECOND;

		for ( int i = 0; i < samples; ++i ) {
			// the delay of the first tap goes from 0 to a window, the other one is half a window further
			double phase = (1.0 - ratio) * (t0 + (double)i / rate) / 0.06;
			double p1 = phase - floor( phase ), p2 = p1 + 0.5 - floor( p1 + 0.5 );
			float w1 = (float)sin( M_PI * p1 ), w2 = (float)sin( M_PI * p2 );
			w1 *= w1;
			w2 *= w2;
			for ( int j = 0; j < n; ++j ) {
				float x = in[i * channels + j];
				float y = s->line[j].read( 2.0 + p1 * window ) * w1 + s->line[j].read( 2.0 + p2 * window ) * w2;
				s->line[j].write( x );
				out[i * channels + j] = y;
			}
			for ( int j = n; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j];
		}
		return true;
	}

private:
	struct State {
		AudioDsp::Delay line[AudioDsp::MAXCHANNELS];
	};
	AudioStates<State> states;
	Parameter *semitones;
};

#endif //AUDIOPITCH_H
