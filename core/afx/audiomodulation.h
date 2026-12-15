#ifndef AUDIOMODULATION_H
#define AUDIOMODULATION_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Effects made of a delay, or a phase, moved by a slow oscillator: chorus, flanger, phaser and vibrato.
// The oscillator follows the time of the sound, there is nothing to remember about it.
class AudioModulation : public AudioFilter
{
	Q_OBJECT
public:
	enum Mode { CHORUS, FLANGER, PHASER, VIBRATO };

	AudioModulation( QString id, QString name ) : AudioFilter( id, name ) {
		mode = addParameter( "mode", tr("Effect:"), Parameter::PCHOICE, CHORUS, 0,
			QStringList() << tr("Chorus") << tr("Flanger") << tr("Phaser") << tr("Vibrato"), false );
		rate = addParameter( "rate", tr("Speed:"), Parameter::PDOUBLE, 0.8, 0.05, 10.0, false, " Hz" );
		depth = addParameter( "depth", tr("Depth:"), Parameter::PDOUBLE, 60.0, 0.0, 100.0, true, " %" );
		mix = addParameter( "mix", tr("Level:"), Parameter::PDOUBLE, 60.0, 0.0, 100.0, true, " %" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate_ = f->profile.getAudioSampleRate();
		if ( samples <= 0 || rate_ <= 0 )
			return true;
		const float *in = (const float*)src->data();
		float *out = (float*)dst->data();
		State *s = states.get( f->pts(), (double)samples * MICROSECOND / rate_ );

		int n = qMin( channels, int( AudioDsp::MAXCHANNELS ) );
		for ( int j = 0; j < n; ++j )
			s->line[j].resize( (int)(0.03 * rate_) + 4 );
		int m = getParamValue( mode ).toInt();
		double hz = getParamValue( rate ).toDouble();
		float dp = getParamValue( depth, f->pts() ).toFloat() / 100.0f;
		float level = getParamValue( mix, f->pts() ).toFloat() / 100.0f;
		// the dry sound and the delayed one count for half each at the full level
		float wetGain = m == VIBRATO ? 1.0f : 0.5f * level;
		float dryGain = m == VIBRATO ? 0.0f : 1.0f - 0.5f * level;
		double t0 = f->pts() / MICROSECOND;

		for ( int i = 0; i < samples; ++i ) {
			double t = t0 + (double)i / rate_;
			for ( int j = 0; j < n; ++j ) {
				// a quarter of a cycle between the channels widens the sound
				float lfo = (float)sin( 2.0 * M_PI * (hz * t + 0.25 * j) );
				float x = in[i * channels + j], wet;
				if ( m == PHASER ) {
					wet = phase( s, j, x + 0.4f * s->last[j], lfo, dp, rate_ );
					s->last[j] = wet;
					// a phaser is the sound added to its own shifted copy
					wet = (x + wet) * 0.5f;
					out[i * channels + j] = x * (1.0f - level) + wet * level;
					continue;
				}
				double ms;
				if ( m == CHORUS )
					ms = 18.0 + 7.0 * dp * lfo;
				else if ( m == FLANGER )
					ms = 2.5 + 2.0 * dp * lfo;
				else
					ms = 6.0 + 5.0 * dp * lfo;
				wet = s->line[j].read( qMax( 1.0, ms * rate_ / 1000.0 ) );
				s->line[j].write( x + (m == FLANGER ? 0.5f * wet : 0.0f) );
				out[i * channels + j] = x * dryGain + wet * wetGain;
			}
			for ( int j = n; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j];
		}
		return true;
	}

private:
	struct State {
		State() { memset( z, 0, sizeof( z ) ); memset( last, 0, sizeof( last ) ); }
		AudioDsp::Delay line[AudioDsp::MAXCHANNELS];
		float z[AudioDsp::MAXCHANNELS][4];
		float last[AudioDsp::MAXCHANNELS];
	};
	AudioStates<State> states;

	// four all pass filters, with a cut off swept over two octaves and a half around 700 Hz at the full depth
	float phase( State *s, int j, float x, float lfo, float dp, int sampleRate ) {
		double hz = 700.0 * pow( 2.0, 1.25 * dp * lfo );
		double w = tan( M_PI * qMin( hz, sampleRate * 0.45 ) / sampleRate );
		float a = (float)((w - 1.0) / (w + 1.0));
		for ( int k = 0; k < 4; ++k ) {
			float y = a * x + s->z[j][k];
			s->z[j][k] = x - a * y;
			x = y;
		}
		return x;
	}

	Parameter *mode, *rate, *depth, *mix;
};

#endif //AUDIOMODULATION_H
