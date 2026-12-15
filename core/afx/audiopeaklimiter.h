#ifndef AUDIOPEAKLIMITER_H
#define AUDIOPEAKLIMITER_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiolimiter.h"
#include "engine/util.h"



// The limiter of the mix, on a clip: the peaks do not go above the ceiling, the rest is untouched.
class AudioPeakLimiter : public AudioFilter
{
	Q_OBJECT
public:
	AudioPeakLimiter( QString id, QString name ) : AudioFilter( id, name ) {
		gain = addParameter( "gain", tr("Input gain:"), Parameter::PDOUBLE, 0.0, 0.0, 24.0, true, " dB" );
		ceiling = addParameter( "ceiling", tr("Ceiling:"), Parameter::PDOUBLE, -1.0, -12.0, 0.0, false, " dB" );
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
		float g = AudioDsp::dbToGain( getParamValue( gain, f->pts() ).toDouble() );
		float gStep = (AudioDsp::dbToGain( getParamValue( gain, f->pts() + duration ).toDouble() ) - g) / samples;
		for ( int i = 0; i < samples; ++i ) {
			for ( int j = 0; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j] * g;
			g += gStep;
		}
		limiter.setCeiling( AudioDsp::dbToGain( getParamValue( ceiling ).toDouble() ) );
		limiter.process( out, samples, channels, rate, f->pts() );
		return true;
	}

private:
	AudioLimiter limiter;
	Parameter *gain, *ceiling;
};

#endif //AUDIOPEAKLIMITER_H
