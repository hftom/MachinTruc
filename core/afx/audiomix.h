#ifndef AUDIOMIX_H
#define AUDIOMIX_H

#include "afx/audiofilter.h"



// Plain sum. Samples may exceed full scale here, the limiter applied
// to the final mix takes care of it.
class AudioMix : public AudioFilter
{
public:
	AudioMix( QString id = "AudioMix", QString name = "AudioMix" ) : AudioFilter( id, name ) {}

	bool process( Frame *first, Buffer *buf1, Frame *second, Buffer *buf2, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		Q_UNUSED( second );
		int n = first->audioSamples() * first->profile.getAudioChannels();
		float *in1 = (float*)buf1->data();
		float *in2 = (float*)buf2->data();
		float *out = (float*)dst->data();

		for ( int i = 0; i < n; ++i )
			out[i] = in1[i] + in2[i];

		return true;
	}
};

#endif //AUDIOMIX_H
