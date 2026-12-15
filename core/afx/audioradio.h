#ifndef AUDIORADIO_H
#define AUDIORADIO_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// A voice heard through a small speaker: a narrow band, steep on both sides, and a little saturation.
class AudioRadio : public AudioFilter
{
	Q_OBJECT
public:
	enum Mode { TELEPHONE, WALKIE, MEGAPHONE };

	AudioRadio( QString id, QString name ) : AudioFilter( id, name ) {
		mode = addParameter( "mode", tr("Device:"), Parameter::PCHOICE, TELEPHONE, 0,
			QStringList() << tr("Telephone") << tr("Walkie-talkie") << tr("Megaphone"), false );
		distortion = addParameter( "distortion", tr("Distortion:"), Parameter::PDOUBLE, 30.0, 0.0, 100.0, true, " %" );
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

		static const double bands[3][2] = { { 300, 3400 }, { 450, 2800 }, { 700, 4500 } };
		int m = qBound( 0, getParamValue( mode ).toInt(), 2 );
		for ( int k = 0; k < 2; ++k ) {
			s->hp[k].highPass( bands[m][0], rate );
			s->lp[k].lowPass( qMin( bands[m][1], rate * 0.45 ), rate );
		}
		float g = 1.0f + 9.0f * getParamValue( distortion, f->pts() ).toFloat() / 100.0f;
		float norm = 1.0f / tanhf( g );
		int n = qMin( channels, int( AudioDsp::MAXCHANNELS ) );

		for ( int i = 0; i < samples; ++i ) {
			for ( int j = 0; j < n; ++j ) {
				float x = in[i * channels + j];
				for ( int k = 0; k < 2; ++k )
					x = s->lp[k].run( s->hp[k].run( x, j ), j );
				// a megaphone clips, the others round off
				out[i * channels + j] = m == MEGAPHONE ? qBound( -1.0f, x * g, 1.0f ) * 0.8f : tanhf( g * x ) * norm;
			}
			for ( int j = n; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j];
		}
		return true;
	}

private:
	struct State {
		AudioDsp::Biquad hp[2], lp[2];
	};
	AudioStates<State> states;
	Parameter *mode, *distortion;
};

#endif //AUDIORADIO_H
