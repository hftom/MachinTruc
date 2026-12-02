#ifndef AUDIODUCKER_H
#define AUDIODUCKER_H

#include <math.h>

#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Lowers its clip while something else is heard on the other tracks.
// It needs the other tracks, so the composer calls duck() when mixing;
// the usual process() does nothing.
class AudioDucker : public AudioFilter
{
	Q_OBJECT
public:
	AudioDucker( QString id, QString name ) : AudioFilter( id, name ) {
		amount = addParameter( "amount", tr("Reduction:"), Parameter::PDOUBLE, 12.0, 0.0, 40.0, true, " dB" );
		threshold = addParameter( "threshold", tr("Voice threshold:"), Parameter::PDOUBLE, -35.0, -60.0, 0.0, false, " dB" );
		attack = addParameter( "attack", tr("Fade down:"), Parameter::PDOUBLE, 150.0, 10.0, 1000.0, false, " ms" );
		release = addParameter( "release", tr("Fade up:"), Parameter::PDOUBLE, 800.0, 50.0, 3000.0, false, " ms" );
	}

	// key is the sum of the tracks to listen to
	void duck( float *data, const float *key, int samples, int channels, int rate, double pts ) {
		if ( samples <= 0 || rate <= 0 )
			return;
		State *s = states.get( pts, (double)samples * MICROSECOND / rate );

		float level = pow( 10.0, getParamValue( threshold ).toDouble() / 20.0 );
		float target = -getParamValue( amount, pts ).toFloat();
		// time constants such that the fade is mostly done after the given time
		float down = 1.0f - exp( -3000.0 / (qMax( getParamValue( attack ).toDouble(), 1.0 ) * rate) );
		float up = 1.0f - exp( -3000.0 / (qMax( getParamValue( release ).toDouble(), 1.0 ) * rate) );
		// stay down between words
		int hold = rate * 4 / 10;

		for ( int i = 0; i < samples; ++i ) {
			float peak = 0;
			for ( int j = 0; j < channels; ++j )
				peak = qMax( peak, fabsf( key[i * channels + j] ) );
			if ( peak > level )
				s->hold = hold;
			else if ( s->hold > 0 )
				--s->hold;

			float wanted = s->hold > 0 ? target : 0.0f;
			s->db += (wanted - s->db) * (wanted < s->db ? down : up);
			float g = pow( 10.0f, s->db / 20.0f );
			for ( int j = 0; j < channels; ++j )
				data[i * channels + j] *= g;
		}
	}

private:
	struct State {
		State() : db( 0 ), hold( 0 ) {}
		float db;
		int hold;
	};
	AudioStates<State> states;
	Parameter *amount, *threshold, *attack, *release;
};

#endif //AUDIODUCKER_H
