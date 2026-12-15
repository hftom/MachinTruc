#ifndef AUDIOLIMITER_H
#define AUDIOLIMITER_H

#include <QVector>

#include "afx/audiostate.h"



// Keeps the mix below full scale. Samples are left untouched as long as
// nothing exceeds the ceiling. No latency.
class AudioLimiter
{
public:
	AudioLimiter() : level( 0.966f ) {}

	// linear, -0.3 dBFS by default
	void setCeiling( float c ) { level = c; }
	float ceiling() const { return level; }

	// samples are interleaved
	void process( float *data, int samples, int channels, int rate, double pts ) {
		if ( samples <= 0 || channels <= 0 || rate <= 0 )
			return;
		State *s = states.get( pts, (double)samples * 1000000.0 / rate );

		// gain required by each sample
		gains.resize( samples );
		for ( int i = 0; i < samples; ++i ) {
			float peak = 0;
			for ( int j = 0; j < channels; ++j )
				peak = qMax( peak, fabsf( data[i * channels + j] ) );
			gains[i] = peak > ceiling() ? ceiling() / peak : 1.0f;
		}
		// come down smoothly before the peaks (2 ms), as far as the chunk allows
		float step = 1.0f / (0.002f * rate);
		for ( int i = samples - 2; i >= 0; --i )
			gains[i] = qMin( gains[i], gains[i + 1] + step );

		float release = 1.0f - expf( -1.0f / (0.08f * rate) );
		float gain = s->gain;
		for ( int i = 0; i < samples; ++i ) {
			gain = qMin( gains[i], gain + (1.0f - gain) * release );
			if ( gain > 0.9999f && gains[i] >= 1.0f )
				gain = 1.0f;
			if ( gain < 1.0f ) {
				for ( int j = 0; j < channels; ++j )
					data[i * channels + j] *= gain;
			}
		}
		s->gain = gain;
	}

private:
	float level;
	struct State {
		State() : gain( 1.0f ) {}
		float gain;
	};
	AudioStates<State> states;
	QVector<float> gains;
};

#endif //AUDIOLIMITER_H
