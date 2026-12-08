#ifndef AUDIOCROSSFADE_H
#define AUDIOCROSSFADE_H

#include <math.h>

#include "afx/audiofilter.h"
#include "engine/util.h"



// The first sound goes down while the second one comes up. By default the sum of their powers stays the same, so that two
// different sounds do not dip by about 3 dB in the middle; the constant amplitude is right for two copies of one sound.
class AudioCrossFade : public AudioFilter
{
	Q_OBJECT
public:
	AudioCrossFade( QString id, QString name ) : AudioFilter( id, name ) {
		law = addParameter( "law", tr("Law:"), Parameter::PCHOICE, 1, 0,
			QStringList() << tr("Constant amplitude") << tr("Constant power"), false );
		// a project saved before this choice has no value for it: it is the default, which is the right one for most sounds
		addCurveParameter();
	}

	bool process( Frame *first, Buffer *buf1, Frame *second, Buffer *buf2, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		// ATTENTION: first or second can be NULL (but not both)
		// a NULL frame is considered silent.
		Frame *f = first ? first : second;
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		const float *in1 = first ? (const float*)buf1->data() : NULL;
		const float *in2 = second ? (const float*)buf2->data() : NULL;
		float *out = (float*)dst->data();

		// the gains at the start and at the end of the buffer, between which they go straight
		double d = (double)samples * MICROSECOND / (double)f->profile.getAudioSampleRate();
		double a0, b0, a1, b1;
		gains( getAnimationTime( f->pts() ), a0, b0 );
		gains( getAnimationTime( f->pts() + d ), a1, b1 );
		double da = (a1 - a0) / samples, db = (b1 - b0) / samples;

		for ( int i = 0; i < samples; ++i ) {
			for ( int j = 0; j < channels; ++j ) {
				int k = i * channels + j;
				out[k] = (in1 ? in1[k] * a0 : 0.0) + (in2 ? in2[k] * b0 : 0.0);
			}
			a0 += da;
			b0 += db;
		}
		return true;
	}

private:
	// x is the progress from 0 to 1
	void gains( double x, double &a, double &b ) {
		double u = ease( x );
		if ( getParamValue( law ).toInt() == 1 ) {
			a = cos( u * M_PI / 2.0 );
			b = sin( u * M_PI / 2.0 );
		}
		else {
			a = 1.0 - u;
			b = u;
		}
	}

	Parameter *law;
};

#endif //AUDIOCROSSFADE_H
