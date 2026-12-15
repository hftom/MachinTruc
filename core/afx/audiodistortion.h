#ifndef AUDIODISTORTION_H
#define AUDIODISTORTION_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Saturation of an amplifier, hard clipping, or the coarse sound of old samplers (fewer bits, lower sample rate).
class AudioDistortion : public AudioFilter
{
	Q_OBJECT
public:
	enum Mode { SOFT, HARD, CRUSH };

	AudioDistortion( QString id, QString name ) : AudioFilter( id, name ) {
		mode = addParameter( "mode", tr("Type:"), Parameter::PCHOICE, SOFT, 0,
			QStringList() << tr("Soft saturation") << tr("Hard clipping") << tr("Bit crusher"), false );
		drive = addParameter( "drive", tr("Drive:"), Parameter::PDOUBLE, 12.0, 0.0, 40.0, true, " dB" );
		bits = addParameter( "bits", tr("Bits:"), Parameter::PINT, 8, 1, 16, false );
		reduction = addParameter( "reduction", tr("Sample rate divider:"), Parameter::PINT, 4, 1, 40, false );
		mix = addParameter( "mix", tr("Mix:"), Parameter::PDOUBLE, 100.0, 0.0, 100.0, true, " %" );
		level = addParameter( "level", tr("Output level:"), Parameter::PDOUBLE, -3.0, -30.0, 6.0, true, " dB" );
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

		int m = getParamValue( mode ).toInt();
		float g = AudioDsp::dbToGain( getParamValue( drive, f->pts() ).toDouble() );
		float steps = (float)(1 << (qBound( 1, getParamValue( bits ).toInt(), 16 ) - 1));
		int divider = qMax( 1, getParamValue( reduction ).toInt() );
		float wet = getParamValue( mix, f->pts() ).toFloat() / 100.0f;
		float gain = AudioDsp::dbToGain( getParamValue( level, f->pts() ).toDouble() );
		int n = qMin( channels, int( AudioDsp::MAXCHANNELS ) );

		for ( int i = 0; i < samples; ++i ) {
			bool sample = m == CRUSH && s->count == 0;
			for ( int j = 0; j < n; ++j ) {
				float x = in[i * channels + j], y;
				if ( m == SOFT )
					y = tanhf( g * x );
				else if ( m == HARD )
					y = qBound( -1.0f, g * x, 1.0f );
				else {
					if ( sample )
						s->held[j] = roundf( qBound( -1.0f, g * x, 1.0f ) * steps ) / steps;
					y = s->held[j];
				}
				out[i * channels + j] = x * (1.0f - wet) + y * gain * wet;
			}
			for ( int j = n; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j];
			if ( m == CRUSH && ++s->count >= divider )
				s->count = 0;
		}
		return true;
	}

private:
	struct State {
		State() : count( 0 ) { memset( held, 0, sizeof( held ) ); }
		float held[AudioDsp::MAXCHANNELS];
		int count;
	};
	AudioStates<State> states;
	Parameter *mode, *drive, *bits, *reduction, *mix, *level;
};

#endif //AUDIODISTORTION_H
