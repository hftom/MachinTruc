#ifndef AUDIOTREMOLO_H
#define AUDIOTREMOLO_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "engine/util.h"



// The volume goes up and down at a steady pace. It follows the time of the sound, there is nothing to remember.
class AudioTremolo : public AudioFilter
{
	Q_OBJECT
public:
	AudioTremolo( QString id, QString name ) : AudioFilter( id, name ) {
		rate = addParameter( "rate", tr("Speed:"), Parameter::PDOUBLE, 5.0, 0.1, 20.0, false, " Hz" );
		depth = addParameter( "depth", tr("Depth:"), Parameter::PDOUBLE, 60.0, 0.0, 100.0, true, " %" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate_ = f->profile.getAudioSampleRate();
		if ( samples <= 0 || rate_ <= 0 )
			return true;
		const float *in = (const float*)src->data();
		float *out = (float*)dst->data();
		double duration = (double)samples * MICROSECOND / rate_;
		double hz = getParamValue( rate ).toDouble(), t0 = f->pts() / MICROSECOND;
		float dp = getParamValue( depth, f->pts() ).toFloat() / 100.0f;
		float dpStep = (getParamValue( depth, f->pts() + duration ).toFloat() / 100.0f - dp) / samples;
		for ( int i = 0; i < samples; ++i ) {
			// from 1 down to 1 - depth
			float g = 1.0f - dp * (0.5f - 0.5f * (float)sin( 2.0 * M_PI * hz * (t0 + (double)i / rate_) ));
			for ( int j = 0; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j] * g;
			dp += dpStep;
		}
		return true;
	}

private:
	Parameter *rate, *depth;
};

#endif //AUDIOTREMOLO_H
