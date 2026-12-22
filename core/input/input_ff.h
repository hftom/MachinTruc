#include <atomic>
// kate: tab-indent on; indent-width 4; mixedindent off; indent-mode cstyle; remove-trailing-space on;

#ifndef INPUTFF_H
#define INPUTFF_H

#include <QString>
#include <QSemaphore>

#include "input.h"
#include "ffdecoder.h"
#include "varispeed.h"

// buffer at most N audio output frames.
#define NUMINPUTFRAMES 5



class AudioFrameList
{
public:
	AudioFrameList() : maxSamples( 11520 ),
		bytesPerSample( 4 ),
		sampleRate( 48000 ) {
	}
	~AudioFrameList() {
		while ( !list.isEmpty() )
			delete list.takeFirst();
	}
	void reset( Profile p ) {
		QMutexLocker ml( &mutex );
		while ( !list.isEmpty() )
			delete list.takeFirst();
		bytesPerSample = Profile::bytesPerChannel( &p ) * p.getAudioChannels();
		sampleRate = p.getAudioSampleRate();
		double fps = qMax(p.getVideoFrameRate(), 1.0);
		maxSamples = (((double)sampleRate / fps) + 1) * NUMINPUTFRAMES;
	}
	bool readable( int nSamples ) {
		QMutexLocker ml( &mutex );
		int ns = 0;
		for ( int i = 0; i < list.count(); ++i ) {
			ns += list[i]->available;
			if ( ns >= nSamples )
				return true;
		}
		return false;
	}
	bool writable() {
		QMutexLocker ml( &mutex );
		int ns = 0;
		for ( int i = 0; i < list.count(); ++i ) {
			ns += list[i]->available;
		}
		return ns < maxSamples;
	}
	void read( uint8_t *dst, int nSamples ) {
		QMutexLocker ml( &mutex );
		uint8_t *d = dst;
		while ( nSamples > 0 ) {
			bool shift = false;
			AudioFrame *frame = list.first();
			int ns = frame->available;
			if ( ns > nSamples ) {
				ns = nSamples;
				shift = true;
			}
			int blen = ns * bytesPerSample;
			memcpy( d, frame->buffer->data() + frame->bufOffset, blen );
			if ( shift ) {
				frame->bufOffset += blen;
				frame->available -= ns;
				frame->bufPts += (double)ns * MICROSECOND / (double)sampleRate;
				return;
			}
			delete list.takeFirst();
			nSamples -= ns;
			d += blen;
		}
	}
	double readPts() {
		QMutexLocker ml( &mutex );
		if ( list.isEmpty() )
			return 0;
		return list.first()->bufPts;
	}
	// reads the available samples, at most maxSamples: the buffer of the one who reads holds no more
	int readUpTo( uint8_t *dst, int maxSamples ) {
		QMutexLocker ml( &mutex );
		uint8_t *d = dst;
		int nSamples = 0;
		while ( !list.isEmpty() && list.first()->available <= maxSamples - nSamples ) {
			AudioFrame *frame = list.takeFirst();
			int ns = frame->available;
			int blen = ns * bytesPerSample;
			memcpy( d, frame->buffer->data() + frame->bufOffset, blen );
			nSamples += ns;
			d += blen;
			delete frame;
		}
		return nSamples;
	}
	// reads what is there, at most maxSamples, without waiting
	int readSome( uint8_t *dst, int maxSamples ) {
		QMutexLocker ml( &mutex );
		int nSamples = 0;
		while ( !list.isEmpty() && nSamples < maxSamples ) {
			AudioFrame *frame = list.first();
			int ns = qMin( frame->available, maxSamples - nSamples );
			int blen = ns * bytesPerSample;
			memcpy( dst + nSamples * bytesPerSample, frame->buffer->data() + frame->bufOffset, blen );
			nSamples += ns;
			if ( ns < frame->available ) {
				frame->bufOffset += blen;
				frame->available -= ns;
				frame->bufPts += (double)ns * MICROSECOND / (double)sampleRate;
				break;
			}
			delete list.takeFirst();
		}
		return nSamples;
	}
	int getBytesPerSample() {
		return bytesPerSample;
	}
	void append( AudioFrame *af ) {
		QMutexLocker ml( &mutex );
		list.append( af );
	}
	int count() {
		QMutexLocker ml( &mutex );
		return list.count();
	}

private:
	QList<AudioFrame*> list;
	int maxSamples;

	int bytesPerSample;
	int sampleRate;

	QMutex mutex;
};



class LastDecodedFrame
{
public:
	LastDecodedFrame() : buffer(NULL), type(0), pts(0), orientation(0) {}
	~LastDecodedFrame() {
		if ( buffer )
			BufferPool::globalInstance()->releaseBuffer( buffer );
	}
	void set( Frame *f ) {
		if ( buffer )
			BufferPool::globalInstance()->releaseBuffer( buffer );
		buffer = NULL;
		if ( f ) {
			buffer = f->getBuffer();
			BufferPool::globalInstance()->useBuffer( buffer );
			profile = f->profile;
			type = f->type();
			bitDepth = f->bitDepth;
			pts = f->pts();
			orientation = f->orientation();
		}
	}
	void get( Frame *f, bool backward = false ) {
		Q_UNUSED( backward );
		if ( buffer )
			f->setSharedBuffer( buffer );
		/*if ( backward )
			pts -= profile.getVideoFrameDuration();
		else
			pts += profile.getVideoFrameDuration();*/
		f->setVideoFrame( (Frame::DataType)type, profile.getVideoWidth(), profile.getVideoHeight(), profile.getVideoSAR(),
						  profile.getVideoInterlaced(), profile.getVideoTopFieldFirst(), pts, profile.getVideoFrameDuration(), orientation, 0, bitDepth );
		f->profile = profile;
	}
	bool valid() { return buffer != NULL; }

private:
	Buffer *buffer;
	int type;
	double pts;
	Profile profile;
	int bitDepth;
	int orientation;
};



class VideoResampler
{
public:
	VideoResampler()
		: repeatPTS( 0 ),
		timing( NULL ),
		backward( false )
	{
		reset( 40000 );
	}
	void reset( double dur ) {
		outputPts = 0;
		outputDuration = dur;
		lastDuration = dur;
		repeat = 0;
	}
	// Along a clip which does not go at one speed, what a picture of the project covers of the file changes
	// from one to the next: it is asked of the timing, which is not kept here. NULL: the duration is the
	// same all along.
	void setTiming( const SourceTiming *t, bool back ) {
		timing = t;
		backward = back;
	}
	// where the next picture is, in the file
	void setPosition( double pts ) {
		outputPts = pts;
		refresh();
	}
	void setRepeat( double pts, int r ) {
		repeat = r;
		repeatPTS = pts;
	}
	// to the next picture
	void advance( bool back ) {
		lastDuration = outputDuration;
		if ( back )
			outputPts -= outputDuration;
		else
			outputPts += outputDuration;
		refresh();
	}
	void duplicate( Frame *f, bool back = false ) {
		Q_UNUSED( f );
		double pts;
		if ( back )
			pts = repeatPTS - outputDuration;
		else
			pts = repeatPTS + outputDuration;
		if ( (repeat - 1) > 0 )
			setRepeat( pts, repeat - 1 );
		else
			setRepeat( 0, 0 );
		advance( back );
	}
	// how many more pictures the frame which is shown fills, when delta of it is left after the first one
	int repeatCount( double delta, bool back ) const {
		if ( !timing )
			return (delta + 1) / outputDuration;
		int count = 0;
		double p = back ? outputPts - outputDuration : outputPts + outputDuration;
		double left = delta;
		while ( count < 100000 ) {
			double w = timing->slotWidth( p, !back );
			if ( left + 1 < w )
				break;
			++count;
			left -= w;
			p += back ? -w : w;
		}
		return count;
	}

	double outputPts;
	double outputDuration;
	// the one which the last picture had
	double lastDuration;

	int repeat;
	double repeatPTS;

private:
	void refresh() {
		if ( timing )
			outputDuration = timing->slotWidth( outputPts, !backward );
	}

	const SourceTiming *timing;
	bool backward;
};



class InputFF : public InputBase
{
	Q_OBJECT
public:
	InputFF();
	~InputFF();
	bool open( QString fn );
	void openSeekPlay( QString fn, double p, bool backward = false );
	double seekTo( double p );
	void play( bool b );
	Frame *getVideoFrame();
	Frame *getAudioFrame( int nSamples );

	bool probe( QString fn, Profile *prof );

	// While the thread of the decoding runs it reads the profiles: they are given when it is stopped, by osp()
	void setProfile( const Profile &in, const Profile &out ) {
		if ( isRunning() ) {
			QMutexLocker ml( &profileMutex );
			pendingIn = in;
			pendingOut = out;
			profilePending = true;
			return;
		}
		applyProfile( in, out );
	}

	void osp( QString fn, double p, bool backward );

	// how the clip goes through the file; given while the thread runs, it is taken at the next start like the profiles
	void setSourceTiming( const SourceTiming &t ) override {
		if ( isRunning() ) {
			QMutexLocker ml( &profileMutex );
			pendingTiming = t;
			timingPending = true;
			return;
		}
		applyTiming( t );
	}

protected:
	void applyProfile( const Profile &in, const Profile &out ) {
		InputBase::setProfile( in, out );
		decoder->setProfile( in, out );
		audioFrameList.reset( out );
	}
	void applyTiming( const SourceTiming &t ) {
		timing = t;
		timed = !t.map.isConstant();
	}
	void run();

private:
	void flush();
	void resetVarispeed( double p );
	void resample( Frame *f );
	void resampleBackward( Frame *f );
	// The pictures of a slow clip mixed: only forward, where the next picture of the file can be waited for.
	bool blendOn() const { return timing.blend; }
	void emitBlended();
	void blendBackward();
	// the picture for a moment between the pictures a (before it) and b (after it, or none) of the file
	Frame* blendedPicture( Frame *a, Frame *b, double moment, double width, double dur );
	void dropBlend();

	void runForward();
	void runBackward();

	FFDecoder *decoder;

	QSemaphore *semaphore;

	bool running;

	double seekAndPlayPTS;
	QString seekAndPlayPath;
	bool seekAndPlay;

	QList<Frame*> backwardVideoFrames;
	MQueue<Frame*> reorderedVideoFrames;
	QList<AudioFrame*> backwardAudioFrames;
	int forwardAudioSamples;
	double forwardStartPts;
	int backwardAudioSamples;
	int samplesInBackwardAudioFrames;
	bool playBackward;
	double backwardPts, backwardStartPts;
	bool backwardEof;

	LastDecodedFrame lastFrame;
	VideoResampler videoResampler;
	// the pictures of the file which come before and after the moment of the next picture, and a number for each mix
	// (backward: blendNext is the picture above the moment, kept from a block of the file to the next)
	Frame *blendCur = NULL, *blendNext = NULL;
	bool blendEof = false;
	quint32 blendId = 0;
	// where the moments of a backward clip have got to
	double blendMoment = 0;

	AudioFrameList audioFrameList;

	// told by the thread which decodes, read by the ones which ask for the pictures and the sounds
	std::atomic<bool> eofVideo, eofAudio;
	// the profiles asked for while the thread was running
	QMutex profileMutex;
	Profile pendingIn, pendingOut;
	bool profilePending = false;
	// the speed along the clip, when it is not the same all along
	SourceTiming timing, pendingTiming;
	// the sound of a clip which does not go at one speed
	VarispeedReader varispeed;
	bool timed = false;
	bool timingPending = false;
};

#endif // INPUTFF_H
