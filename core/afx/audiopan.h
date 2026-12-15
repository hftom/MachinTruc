#ifndef AUDIOPAN_H
#define AUDIOPAN_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "engine/util.h"



// Balance between left and right, and width of a stereo sound. Nothing is done to the other layouts.
class AudioPan : public AudioFilter
{
	Q_OBJECT
public:
	AudioPan( QString id, QString name ) : AudioFilter( id, name ) {
		pan = addParameter( "pan", tr("Balance:"), Parameter::PDOUBLE, 0.0, -100.0, 100.0, true, " %" );
		width = addParameter( "width", tr("Width:"), Parameter::PDOUBLE, 100.0, 0.0, 200.0, true, " %" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate = f->profile.getAudioSampleRate();
		const float *in = (const float*)src->data();
		float *out = (float*)dst->data();
		if ( in != out )
			memcpy( out, in, samples * channels * sizeof(float) );
		if ( channels != 2 || samples <= 0 || rate <= 0 )
			return true;

		double duration = (double)samples * MICROSECOND / rate;
		float b = getParamValue( pan, f->pts() ).toFloat() / 100.0f;
		float w = getParamValue( width, f->pts() ).toFloat() / 100.0f;
		float bStep = (getParamValue( pan, f->pts() + duration ).toFloat() / 100.0f - b) / samples;
		float wStep = (getParamValue( width, f->pts() + duration ).toFloat() / 100.0f - w) / samples;
		for ( int i = 0; i < samples; ++i ) {
			float l = in[2 * i], r = in[2 * i + 1];
			float mid = (l + r) * 0.5f, side = (l - r) * 0.5f * w;
			// the side where the sound goes keeps its level, the other one goes down
			out[2 * i] = (mid + side) * qMin( 1.0f, 1.0f - b );
			out[2 * i + 1] = (mid - side) * qMin( 1.0f, 1.0f + b );
			b += bStep;
			w += wStep;
		}
		return true;
	}

private:
	Parameter *pan, *width;
};

#endif //AUDIOPAN_H
