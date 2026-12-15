#ifndef AUDIOREVERB_H
#define AUDIOREVERB_H

#include "afx/audiodsp.h"
#include "afx/audiofilter.h"
#include "afx/audiostate.h"
#include "engine/util.h"



// Reverberation of a room, with eight comb filters and four all pass filters on each side (Freeverb).
class AudioReverb : public AudioFilter
{
	Q_OBJECT
public:
	AudioReverb( QString id, QString name ) : AudioFilter( id, name ) {
		room = addParameter( "room", tr("Room size:"), Parameter::PDOUBLE, 50.0, 0.0, 100.0, false, " %" );
		damping = addParameter( "damping", tr("Damping:"), Parameter::PDOUBLE, 50.0, 0.0, 100.0, false, " %" );
		mix = addParameter( "mix", tr("Level:"), Parameter::PDOUBLE, 25.0, 0.0, 100.0, true, " %" );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		int rate = f->profile.getAudioSampleRate();
		if ( samples <= 0 || rate <= 0 )
			return true;
		const float *in = (const float*)src->data();
		float *out = (float*)dst->data();
		double duration = (double)samples * MICROSECOND / rate;
		State *s = states.get( f->pts(), duration );
		s->prepare( rate );

		float feedback = 0.7f + 0.28f * getParamValue( room ).toFloat() / 100.0f;
		float damp = 0.4f * getParamValue( damping ).toFloat() / 100.0f;
		float level = getParamValue( mix, f->pts() ).toFloat() / 100.0f;
		float levelStep = (getParamValue( mix, f->pts() + duration ).toFloat() / 100.0f - level) / samples;

		for ( int i = 0; i < samples; ++i ) {
			float sum = 0;
			for ( int j = 0; j < channels; ++j )
				sum += in[i * channels + j];
			float input = sum / channels * WETGAIN;
			float wet[2];
			for ( int side = 0; side < 2; ++side ) {
				float v = 0;
				for ( int c = 0; c < COMBS; ++c )
					v += s->comb[side][c].run( input, feedback, damp );
				for ( int a = 0; a < ALLPASSES; ++a )
					v = s->allpass[side][a].run( v );
				wet[side] = v;
			}
			for ( int j = 0; j < channels; ++j )
				out[i * channels + j] = in[i * channels + j] * (1.0f - level) + wet[j & 1] * level;
			level += levelStep;
		}
		return true;
	}

private:
	enum { COMBS = 8, ALLPASSES = 4 };
	// input gain, which gives a reverberation about as loud as the sound at the middle of the level
	static constexpr float WETGAIN = 0.045f;

	struct Comb {
		float run( float x, float feedback, float damp ) {
			float y = buf[pos];
			store = y * (1.0f - damp) + store * damp;
			buf[pos] = x + store * feedback;
			if ( ++pos >= buf.size() )
				pos = 0;
			return y;
		}
		QVector<float> buf;
		int pos = 0;
		float store = 0;
	};

	struct Allpass {
		float run( float x ) {
			float y = buf[pos];
			buf[pos] = x + y * 0.5f;
			if ( ++pos >= buf.size() )
				pos = 0;
			return y - x;
		}
		QVector<float> buf;
		int pos = 0;
	};

	struct State {
		State() : rate( 0 ) {}
		void prepare( int r ) {
			if ( r == rate )
				return;
			rate = r;
			static const int combs[COMBS] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
			static const int allpasses[ALLPASSES] = { 556, 441, 341, 225 };
			for ( int side = 0; side < 2; ++side ) {
				// the other side is a little longer: this is what makes it stereo
				int spread = side * 23;
				for ( int c = 0; c < COMBS; ++c ) {
					comb[side][c] = Comb();
					comb[side][c].buf = QVector<float>( (combs[c] + spread) * r / 44100, 0.0f );
				}
				for ( int a = 0; a < ALLPASSES; ++a ) {
					allpass[side][a] = Allpass();
					allpass[side][a].buf = QVector<float>( (allpasses[a] + spread) * r / 44100, 0.0f );
				}
			}
		}
		int rate;
		Comb comb[2][COMBS];
		Allpass allpass[2][ALLPASSES];
	};
	AudioStates<State> states;
	Parameter *room, *damping, *mix;
};

#endif //AUDIOREVERB_H
