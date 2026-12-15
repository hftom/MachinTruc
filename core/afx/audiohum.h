#ifndef AUDIOHUM_H
#define AUDIOHUM_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Removes the hum of the mains (50 or 60 Hz) and of its harmonics, with narrow notch filters.
class AudioHum : public AudioFilter
{
	Q_OBJECT
public:
	AudioHum( QString id, QString name ) : AudioFilter( id, name ) {
		mains = addParameter( "mains", tr("Mains:"), Parameter::PCHOICE, 0, 0,
			QStringList() << tr("50 Hz") << tr("60 Hz"), false );
		harmonics = addParameter( "harmonics", tr("Harmonics:"), Parameter::PINT, 4, 1, 8, false );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate = f->profile.getAudioSampleRate();
		if ( samples <= 0 || rate <= 0 )
			return true;
		const float *in = (const float*)src->data();
		float *out = (float*)dst->data();
		if ( in != out )
			memcpy( out, in, samples * channels * sizeof(float) );
		State *s = states.get( f->pts(), (double)samples * MICROSECOND / rate );

		double base = getParamValue( mains ).toInt() == 1 ? 60.0 : 50.0;
		int count = qBound( 1, getParamValue( harmonics ).toInt(), 8 );
		int n = qMin( channels, int( AudioDsp::MAXCHANNELS ) );
		for ( int h = 0; h < count; ++h ) {
			double freq = base * (h + 1);
			if ( freq >= rate * 0.45 )
				break;
			s->notch[h].notch( freq, 30.0, rate );
			for ( int j = 0; j < n; ++j ) {
				for ( int i = 0; i < samples; ++i )
					out[i * channels + j] = s->notch[h].run( out[i * channels + j], j );
			}
		}
		return true;
	}

private:
	struct State {
		AudioDsp::Biquad notch[8];
	};
	AudioStates<State> states;
	Parameter *mains, *harmonics;
};

#endif //AUDIOHUM_H
