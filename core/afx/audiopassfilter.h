#ifndef AUDIOPASSFILTER_H
#define AUDIOPASSFILTER_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Cuts what is under the low cut (rumble, wind) and above the high cut (hiss).
class AudioPassFilter : public AudioFilter
{
	Q_OBJECT
public:
	AudioPassFilter( QString id, QString name ) : AudioFilter( id, name ) {
		lowCut = addParameter( "lowCut", tr("Low cut:"), Parameter::PDOUBLE, 100.0, 0.0, 1000.0, false, " Hz" );
		highCut = addParameter( "highCut", tr("High cut:"), Parameter::PDOUBLE, 12000.0, 1000.0, 20000.0, false, " Hz" );
		slope = addParameter( "slope", tr("Slope:"), Parameter::PCHOICE, 0, 0,
			QStringList() << tr("12 dB per octave") << tr("24 dB per octave"), false );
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

		int stages = getParamValue( slope ).toInt() == 1 ? 2 : 1;
		double low = getParamValue( lowCut ).toDouble(), high = getParamValue( highCut ).toDouble();
		// a cut at the end of its range is no cut
		bool useLow = low >= 10.0, useHigh = high < 19500.0 && high < rate / 2.0;
		int n = qMin( channels, int( AudioDsp::MAXCHANNELS ) );
		for ( int k = 0; k < stages; ++k ) {
			if ( useLow ) {
				s->hp[k].highPass( low, rate );
				for ( int j = 0; j < n; ++j ) {
					for ( int i = 0; i < samples; ++i )
						out[i * channels + j] = s->hp[k].run( out[i * channels + j], j );
				}
			}
			if ( useHigh ) {
				s->lp[k].lowPass( high, rate );
				for ( int j = 0; j < n; ++j ) {
					for ( int i = 0; i < samples; ++i )
						out[i * channels + j] = s->lp[k].run( out[i * channels + j], j );
				}
			}
		}
		return true;
	}

private:
	struct State {
		AudioDsp::Biquad hp[2], lp[2];
	};
	AudioStates<State> states;
	Parameter *lowCut, *highCut, *slope;
};

#endif //AUDIOPASSFILTER_H
