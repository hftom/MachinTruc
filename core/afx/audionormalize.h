#ifndef AUDIONORMALIZE_H
#define AUDIONORMALIZE_H

#include <math.h>

#include "afx/audioanalyzedfilter.h"



// Constant gain bringing the analyzed clip to the target loudness.
class AudioNormalize : public AudioAnalyzedFilter
{
	Q_OBJECT
public:
	AudioNormalize( QString id, QString name ) : AudioAnalyzedFilter( id, name ) {
		addParameter( "analysis", tr("Loudness:"), Parameter::PANALYSIS, "", "", "", false );
		target = addParameter( "target", tr("Target:"), Parameter::PDOUBLE, -14.0, -30.0, -8.0, false, " LUFS" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int n = f->audioSamples() * f->profile.getAudioChannels();
		float *in = (float*)src->data();
		float *out = (float*)dst->data();

		float gain = 1.0f;
		if ( ready )
			gain = pow( 10.0, qBound( -30.0, getParamValue( target ).toDouble() - loudness, 30.0 ) / 20.0 );

		for ( int i = 0; i < n; ++i )
			out[i] = in[i] * gain;
		return true;
	}

private:
	Parameter *target;
};

#endif //AUDIONORMALIZE_H
