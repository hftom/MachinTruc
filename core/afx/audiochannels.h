#ifndef AUDIOCHANNELS_H
#define AUDIOCHANNELS_H

#include "afx/audiofilter.h"



// Rearranges the two channels of a stereo sound: mono sources recorded on one side, swapped cables, opposed phases.
class AudioChannels : public AudioFilter
{
	Q_OBJECT
public:
	enum Mode { MONO, LEFT, RIGHT, SWAP, INVERT };

	AudioChannels( QString id, QString name ) : AudioFilter( id, name ) {
		mode = addParameter( "mode", tr("Mode:"), Parameter::PCHOICE, MONO, 0,
			QStringList() << tr("Mix to mono") << tr("Left channel on both sides") << tr("Right channel on both sides")
				<< tr("Swap left and right") << tr("Invert the phase"), false );
	}

	bool process( Frame *f, Buffer *src, Buffer *dst, Profile *p ) {
		Q_UNUSED( p );
		int samples = f->audioSamples(), channels = f->profile.getAudioChannels();
		const float *in = (const float*)src->data();
		float *out = (float*)dst->data();
		if ( in != out )
			memcpy( out, in, samples * channels * sizeof(float) );
		if ( channels != 2 )
			return true;
		int m = getParamValue( mode ).toInt();
		for ( int i = 0; i < samples; ++i ) {
			float l = in[2 * i], r = in[2 * i + 1];
			switch ( m ) {
			case MONO: out[2 * i] = out[2 * i + 1] = (l + r) * 0.5f; break;
			case LEFT: out[2 * i] = out[2 * i + 1] = l; break;
			case RIGHT: out[2 * i] = out[2 * i + 1] = r; break;
			case SWAP: out[2 * i] = r; out[2 * i + 1] = l; break;
			case INVERT: out[2 * i + 1] = -r; break;
			}
		}
		return true;
	}

private:
	Parameter *mode;
};

#endif //AUDIOCHANNELS_H
