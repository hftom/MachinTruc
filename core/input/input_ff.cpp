// kate: tab-indent on; indent-width 4; mixedindent off; indent-mode cstyle; remove-trailing-space on;

#include <QtConcurrentRun>

#include "input/input_ff.h"

#define BACKWARDLEN MICROSECOND
#define AUDIODRIFTMAX 100000



InputFF::InputFF() : InputBase(),
	decoder( new FFDecoder() ),
	semaphore( new QSemaphore( 1 ) ),
	running( false ),
	seekAndPlayPTS( 0 ),
	seekAndPlay( false ),
	forwardAudioSamples( 0 ),
	forwardStartPts( 0 ),
	backwardAudioSamples( 0 ),
	samplesInBackwardAudioFrames(0),
	playBackward( false ),
	backwardPts( 0 ),
	backwardStartPts( 0 ),
	backwardEof( false ),
	eofVideo( false ),
	eofAudio( false )
{
	inputType = FFMPEG;
}



InputFF::~InputFF()
{
	play( false );
	wait();
	delete decoder;
	flush();
}



void InputFF::dropBlend()
{
	delete blendCur;
	delete blendNext;
	blendCur = blendNext = NULL;
	blendEof = false;
}



void InputFF::flush()
{
	Frame *f;
	dropBlend();
	while ( (f = reorderedVideoFrames.dequeue()) )
		delete f;
	while ( !backwardVideoFrames.isEmpty() )
		delete backwardVideoFrames.takeFirst();
	while ( !backwardAudioFrames.isEmpty() )
		delete backwardAudioFrames.takeFirst();

	lastFrame.set( NULL );
	audioFrameList.reset( outProfile );
	videoResampler.reset( outProfile.getVideoFrameDuration() );
	videoResampler.setTiming( timed ? &timing : NULL, playBackward );
	eofVideo = eofAudio = false;
	backwardEof = false;
	forwardAudioSamples = 0;
	backwardAudioSamples = 0;
	samplesInBackwardAudioFrames = 0;
}




bool InputFF::open( QString fn )
{
	bool ok = decoder->open( fn );
	if ( ok )
		sourceName = fn;

	flush();

	return ok;
}



bool InputFF::probe( QString fn, Profile *prof )
{
	return decoder->probe( fn, prof );
}



double InputFF::seekTo( double p )
{
	flush();
	mmiSeek();
	--mmi;

	if ( playBackward ) {
		p = qMin( p, inProfile.getStreamStartTime() + inProfile.getStreamDuration() - inProfile.getVideoFrameDuration() );
		backwardPts = backwardStartPts = p;
		double target = backwardPts - BACKWARDLEN;
		if ( target <= inProfile.getStreamStartTime() ) {
			target = inProfile.getStreamStartTime();
			backwardEof = true;
		}
		Frame *f = new Frame( NULL );
		AudioFrame *af = new AudioFrame( audioFrameList.getBytesPerSample(), outProfile.getAudioSampleRate() );
		bool ok = decoder->seekTo( target, f, af );
		if ( timed )
			resetVarispeed( p );
		if ( af->buffer ) {
			backwardAudioFrames.append( af );
			backwardAudioSamples += af->available;
			samplesInBackwardAudioFrames += af->available;
		}
		else {
			delete af;
			// as forward: nothing is coming, whoever waits for it is told
			eofAudio = true;
		}
		if ( ok && f->getBuffer() ) {
			backwardVideoFrames.append( f );
			videoResampler.reset( outProfile.getVideoFrameDuration() );
			videoResampler.setTiming( timed ? &timing : NULL, true );
			videoResampler.setPosition( p );
			return f->pts();
		}
		else {
			delete f;
			eofVideo = true;
		}
	}
	else {
		Frame *f = new Frame();
		AudioFrame *af = new AudioFrame( audioFrameList.getBytesPerSample(), outProfile.getAudioSampleRate() );
		bool ok = decoder->seekTo( p, f, af );
		if ( timed )
			resetVarispeed( p );
		if ( af->buffer ) {
			audioFrameList.append( af );
			forwardAudioSamples += af->available;
			forwardStartPts = p;
		}
		else {
			delete af;
			eofAudio = true;
		}
		if ( ok && f->getBuffer() ) {
			lastFrame.set( f );
			videoResampler.reset( outProfile.getVideoFrameDuration() );
			videoResampler.setTiming( timed ? &timing : NULL, false );
			// The pictures come from where the clip is asked to start, not from the first picture which was found: that one is on a
			// picture of the file, up to half of one away. Where the clip is slow that is a long time (5 ms of file are 0.4 s of
			// the clip at a speed of 0.01) and everything which follows would be that much too early.
			videoResampler.setPosition( timed ? p : f->pts() );
			if ( blendOn() ) {
				blendCur = f;
				return f->pts();
			}
			resample( f );
			return f->pts();
		}
		else {
			delete f;
			eofVideo = true;
		}
	}

	return p;
}



/* openSeekPlay is asynchronous and as such it could be called again before open and seek
 * have completed. So the need for a mutex that is also required in getVideoFrame/getAudioFrame
 * since we want to wait for seek completion before asking for a frame.
 * We use a semaphore here because a mutex must be locked and unlocked in the same thread
 * but we have to lock in openSeekPlay (main thread) and unlock in run (other thread).
 * This SemaphoreLocker used in getVideoFrame/getAudioFrame behaves like QMutexLocker.*/
class SemaphoreLocker
{
public:
	explicit SemaphoreLocker( QSemaphore *s ) {
		sem = s;
		sem->acquire();
	}
	~SemaphoreLocker() {
		sem->release();
	}

private:
	QSemaphore *sem;
};



void threadOpenSeekPlay( InputFF *that, QString fn, double p, bool backward )
{
	that->osp( fn, p, backward );
}

void InputFF::osp( QString fn, double p, bool backward )
{
	play( false );
	// the thread is stopped: the profiles which were asked for can be given
	{
		QMutexLocker ml( &profileMutex );
		if ( profilePending ) {
			profilePending = false;
			applyProfile( pendingIn, pendingOut );
		}
		if ( timingPending ) {
			timingPending = false;
			applyTiming( pendingTiming );
		}
	}
	seekAndPlayPTS = p;
	seekAndPlayPath = fn;
	seekAndPlay = true;
	playBackward = backward;
	start();
}

void InputFF::openSeekPlay( QString fn, double p, bool backward )
{
	// We want this function to return as soon as possible,
	// but in some cases it may block too long in play(), particularly
	// if we are seeking in backward mode.
	// Thus, we delegate the work to InputFF::osp that we
	// call from a separate thread.
	semaphore->acquire();
	QtConcurrent::run( threadOpenSeekPlay, this, fn, p, backward );
}



void InputFF::play( bool b )
{
	if ( !b ) {
		running = false;
		wait();
	}
	else {
		running = true;
		start();
	}
}



void InputFF::run()
{
	if ( seekAndPlay ) {
		if ( seekAndPlayPath != sourceName || outProfile.hasVideo() != decoder->haveVideo || outProfile.hasAudio() != decoder->haveAudio )
			open( seekAndPlayPath );
		seekTo( seekAndPlayPTS );
		seekAndPlay = false;
		running = true;
		semaphore->release();
	}

	// in case file has moved
	if ( !decoder->formatCtx ) {
		decoder->endOfFile = FFDecoder::EofPacket | FFDecoder::EofAudioPacket | FFDecoder::EofVideoPacket | FFDecoder::EofAudio | FFDecoder::EofVideo;
		// whoever waits for a picture or a sound is told there is none
		eofVideo = eofAudio = true;
		running = false;
	}

	if ( playBackward )
		runBackward();
	else
		runForward();
}



void InputFF::runForward()
{
	int doWait;
	Frame *f;
	double oasr = outProfile.getAudioSampleRate();

	while ( running ) {
		doWait = 1;

		if ( decoder->haveVideo && !eofVideo && blendOn() ) {
			if ( reorderedVideoFrames.count() < 3 ) {
				emitBlended();
				doWait = 0;
			}
		}
		else if ( decoder->haveVideo && !eofVideo ) {
			if ( reorderedVideoFrames.count() < 3 ) {
				f = new Frame();
				// resample if necessary
				if ( videoResampler.repeat && lastFrame.valid() ) {
					// duplicate previous frame
					lastFrame.get( f );
					videoResampler.duplicate( f );
					f->mmi = mmi;
					f->mmiProvider = mmiProvider;
					reorderedVideoFrames.enqueue( f );
				}
				else {
					mmiIncrement();
					f->mmi = mmi;
					f->mmiProvider = mmiProvider;
					if ( decoder->decodeVideo( f ) ) {
						lastFrame.set( f );
						resample ( f );
					}
					else
						delete f;
				}

				if ( (decoder->endOfFile & FFDecoder::EofVideo) && !videoResampler.repeat )
					eofVideo = true;
				doWait = 0;
			}
		}

		if ( decoder->haveAudio && !eofAudio ) {
			if ( audioFrameList.writable() ) {
				AudioFrame *af = new AudioFrame( audioFrameList.getBytesPerSample(), oasr );
				decoder->decodeAudio( af );
				if ( af->buffer ) {
					double expectedPts = forwardStartPts + ((double)forwardAudioSamples * MICROSECOND / oasr);
					double dpts = af->bufPts - expectedPts;
					if ( dpts > AUDIODRIFTMAX  ) {
						qDebug() << "Inserting silence to compensate audio pts drift : expected" << expectedPts << "got" << af->bufPts;
						AudioFrame *silence = new AudioFrame( audioFrameList.getBytesPerSample(), oasr );
						int ns = qMin( dpts * oasr / MICROSECOND, oasr );
						uint8_t* dst = silence->write( 0, ns );
						memset( dst, 0, ns * silence->bytesPerSample );
						silence->writeDone( expectedPts, ns );
						audioFrameList.append( silence );
						forwardAudioSamples += silence->available;
						audioFrameList.append( af );
						forwardAudioSamples += af->available;
					}
					else if ( dpts < -AUDIODRIFTMAX ) {
						qDebug() << "Dropping samples to compensate audio pts drift : expected" << expectedPts << "got" << af->bufPts;
						// the first ones are those which are late: the frame starts after them
						int ns = qMin( -dpts * oasr / MICROSECOND, (double)af->available );
						af->bufOffset += ns * af->bytesPerSample;
						af->available -= ns;
						af->bufPts += (double)ns * MICROSECOND / oasr;
						audioFrameList.append( af );
						forwardAudioSamples += af->available;
					}
					else {
						audioFrameList.append( af );
						forwardAudioSamples += af->available;
					}
				}
				else
					delete af;

				if ( decoder->endOfFile & FFDecoder::EofAudio )
					eofAudio = true;
				doWait = 0;
			}
		}

		if ( decoder->haveVideo && decoder->haveAudio ) {
			if ( eofVideo && eofAudio ) {
				printf("ff.run break\n");
				break;
			}
		}
		else if ( decoder->haveVideo ) {
			if ( eofVideo ) {
				printf("ff.run break\n");
				break;
			}
		}
		else if ( decoder->haveAudio ) {
			if ( eofAudio ) {
				printf("ff.run break\n");
				break;
			}
		}

		if ( doWait ) {
			usleep( 1000 );
		}
	}
}



void InputFF::runBackward()
{
	int doWait;
	bool endVideoSequence = !decoder->haveVideo;
	bool endAudioSequence = !decoder->haveAudio;
	int minSamples = (outProfile.getAudioSampleRate() / outProfile.getVideoFrameRate()) * NUMINPUTFRAMES;
	double frameRate = inProfile.getVideoFrameRate() * (1.0 + (decoder->doYadif > FFDecoder::Yadif1X));

	while ( running ) {
		doWait = 1;

		if ( !endVideoSequence ) {
			bool yes = backwardVideoFrames.count() + reorderedVideoFrames.count() < (frameRate * BACKWARDLEN / MICROSECOND) + 3;
			yes |= reorderedVideoFrames.count() < 3;
			yes |= decoder->haveAudio && !audioFrameList.readable( minSamples );
			if ( yes ) {
				Frame *f = new Frame( NULL );
				if ( decoder->decodeVideo( f ) ) {
					backwardVideoFrames.append( f );
					if ( f->pts() >= backwardPts )
						endVideoSequence = true;
				}
				else {
					delete f;
					endVideoSequence = true;
				}
				if ( backwardVideoFrames.count() > frameRate * 2 ) // broken stream ?
					endVideoSequence = true;
				doWait = 0;
			}
		}

		if ( !endAudioSequence ) {
			bool yes = !audioFrameList.readable( minSamples * 3 );
			yes |= decoder->haveVideo && reorderedVideoFrames.count() < 3;
			if ( yes ) {
				AudioFrame *af = new AudioFrame( audioFrameList.getBytesPerSample(), outProfile.getAudioSampleRate() );
				decoder->decodeAudio( af );
				if ( samplesInBackwardAudioFrames > outProfile.getAudioSampleRate() * 2 ) { // broken stream ?
					delete af;
					endAudioSequence = true;
				}
				else if ( af->available ) {
					double dpts = (double)(backwardAudioSamples + af->available) * MICROSECOND / (double)outProfile.getAudioSampleRate();
					if ( backwardAudioFrames.count() && backwardAudioFrames.first()->bufPts + dpts >= backwardStartPts ) {
						af->available -= ((backwardAudioFrames.first()->bufPts + dpts - backwardStartPts) * (double)outProfile.getAudioSampleRate() / MICROSECOND) - 0.5;
						if ( af->available <= 0 )
							delete af;
						else {
							backwardAudioSamples += af->available;
							samplesInBackwardAudioFrames += af->available;
							backwardAudioFrames.append( af );
						}
						endAudioSequence = true;
					}
					else {
						backwardAudioSamples += af->available;
						samplesInBackwardAudioFrames += af->available;
						backwardAudioFrames.append( af );
					}
				}
				else {
					delete af;
					endAudioSequence = true;
				}
				doWait = 0;
			}
		}

		if ( endVideoSequence && endAudioSequence ) {
			double bpts = backwardPts;
			if ( backwardVideoFrames.count() ) {
				bpts = backwardVideoFrames.first()->pts();
				if ( backwardVideoFrames.first()->pts() <= inProfile.getStreamStartTime() )
					backwardEof = true;
			}
			else if ( backwardAudioFrames.count() ) {
				bpts = backwardAudioFrames.first()->bufPts;
				if ( backwardAudioFrames.first()->bufPts <= inProfile.getStreamStartTime() )
					backwardEof = true;
			}
			else
				backwardEof = true;

			if ( blendOn() && decoder->haveVideo ) {
				blendBackward();
				bpts = blendMoment;
			}
			while ( !backwardVideoFrames.isEmpty() ) {
				// resample if necessary
				if ( videoResampler.repeat && lastFrame.valid() ) {
					// duplicate previous frame
					Frame *f = new Frame( NULL );
					lastFrame.get( f, true );
					videoResampler.duplicate( f, true );
					f->mmi = mmi;
					f->mmiProvider = mmiProvider;
					reorderedVideoFrames.enqueue( f );
				}
				else {
					Frame *f = backwardVideoFrames.takeLast();
					mmiIncrement();
					f->mmi = mmi;
					f->mmiProvider = mmiProvider;
					lastFrame.set( f );
					resampleBackward( f );
				}
				bpts = videoResampler.outputPts + videoResampler.lastDuration;
			}

			// we don't want to freeze for ever in broken streams
			if ( bpts >= backwardPts )
				backwardPts -= BACKWARDLEN / 2.0;
			else
				backwardPts = bpts;

			while ( !backwardAudioFrames.isEmpty() ) {
				AudioFrame *af = backwardAudioFrames.takeLast();
				if ( !af->available ) {
					delete af;
					continue;
				}
				int bps = audioFrameList.getBytesPerSample();
				int size = af->available * bps;
				Buffer *buffer = BufferPool::globalInstance()->getBuffer( size );
				uint8_t *src = af->buffer->data() + af->bufOffset + size - bps;
				uint8_t *dst = buffer->data();
				af->bufSize = size;
				af->bufOffset = 0;
				while ( size ) {
					memcpy( dst, src, bps );
					src -= bps;
					dst += bps;
					size -= bps;
				}
				BufferPool::globalInstance()->releaseBuffer( af->buffer );
				af->buffer = buffer;

				audioFrameList.append( af );
			}
			samplesInBackwardAudioFrames = 0;

			if ( backwardEof ) {
				eofVideo = eofAudio = true;
				printf("ff.run break\n");
				break;
			}
			else {
				double target = backwardPts - BACKWARDLEN;
				if ( target <= inProfile.getStreamStartTime() ) {
					target = inProfile.getStreamStartTime();
					backwardEof = true;
				}
				Frame *f = new Frame( NULL );
				AudioFrame *af = new AudioFrame( audioFrameList.getBytesPerSample(), outProfile.getAudioSampleRate() );
				bool ok = decoder->seekTo( target, f, af );
				if ( af->buffer ) {
					backwardAudioSamples += af->available;
					samplesInBackwardAudioFrames += af->available;
					if ( !decoder->haveVideo && af->bufPts == 0 )
						af->bufPts = target;
					backwardAudioFrames.append( af );
				}
				else
					delete af;
				if ( ok && f->getBuffer() )
					backwardVideoFrames.append( f );
				else
					delete f;
			}
			endVideoSequence = !decoder->haveVideo;
			endAudioSequence = !decoder->haveAudio;
		}

		if ( doWait ) {
			usleep( 1000 );
		}
	}
}



// The picture of the next moment of the clip: where it falls between two pictures of the file, a mix of them. When the clip goes
// at least as fast as the file, the one which comes first.
Frame* InputFF::blendedPicture( Frame *a, Frame *b, double moment, double width, double dur )
{
	double w = 0;
	if ( b && width < dur * 0.999 ) {
		double span = b->pts() - a->pts();
		if ( span > 0 )
			w = qBound( 0.0, (moment - a->pts()) / span, 1.0 );
	}
	Frame *f = new Frame();
	// the pictures of the file have their number, given when they are first used
	auto number = [this]( Frame *p ) {
		if ( !p->mmi ) {
			mmiIncrement();
			p->mmi = mmi;
		}
	};
	// where the clip is slower than its file, all its pictures are made from the motion, those which fall on a picture of the file
	// too: a picture of another kind would be a chain of the composer of another kind, built again each time
	bool slow = b && width < dur * 0.999;
	if ( w >= 1.0 / 64 || ( timing.flow && slow ) ) {
		number( a );
		number( b );
	}
	f->mmiProvider = mmiProvider;
	// a mix too close to a picture of the file is that picture, which is not made again
	if ( ( timing.flow && slow && Frame::pairVideo( f, a, b, w ) ) || ( w >= 1.0 / 64 && Frame::mixVideo( f, a, b, w ) ) ) {
		// each one is a picture of its own
		f->mmi = 0x40000000 + (++blendId & 0x3fffffff);
	}
	else {
		f->setSharedBuffer( a->getBuffer() );
		f->setVideoFrame( (Frame::DataType)a->type(), a->profile.getVideoWidth(), a->profile.getVideoHeight(),
			a->profile.getVideoSAR(), a->profile.getVideoInterlaced(), a->profile.getVideoTopFieldFirst(),
			a->pts(), a->profile.getVideoFrameDuration(), a->orientation(), 0, a->bitDepth );
		f->profile = a->profile;
		// a picture of the file has its number, given when it is first used
		if ( !a->mmi ) {
			mmiIncrement();
			a->mmi = mmi;
		}
		f->mmi = a->mmi;
	}
	f->mmiProvider = mmiProvider;
	return f;
}



// Backward, the moments go down: a block of the file has been decoded (it comes in increasing order), and the pictures
// of the moments it covers are made. What is below the moment waits for the next block, the picture above it is kept.
void InputFF::blendBackward()
{
	QList<Frame*> &frames = backwardVideoFrames;
	// the block begins before the end of the last one: those pictures are already there
	if ( blendNext ) {
		while ( !frames.isEmpty() && frames.last()->pts() >= blendNext->pts() )
			delete frames.takeLast();
		frames.append( blendNext );
		blendNext = NULL;
	}
	bool done = false;
	double lastMoment = videoResampler.outputPts;
	while ( !frames.isEmpty() && !done ) {
		double dur = (decoder->doYadif > FFDecoder::Yadif1X) ? frames.first()->profile.getVideoFrameDuration() / 2.0 : frames.first()->profile.getVideoFrameDuration();
		double width = videoResampler.outputDuration;
		double moment = videoResampler.outputPts - width / 2;
		lastMoment = moment;
		// the picture of the file at or before the moment
		int lo = -1;
		for ( int i = frames.count() - 1; i >= 0; --i ) {
			if ( frames[i]->pts() <= moment ) {
				lo = i;
				break;
			}
		}
		if ( lo < 0 ) {
			// the pictures before are in the next block, unless this is the beginning of the file
			if ( !backwardEof )
				break;
			if ( moment < frames.first()->pts() - dur ) {
				done = true;
				break;
			}
			lo = 0;
		}
		// the moments to come are lower: what is above the picture after is not needed
		while ( frames.count() > lo + 2 )
			delete frames.takeLast();
		Frame *a = frames[lo];
		Frame *b = lo + 1 < frames.count() ? frames[lo + 1] : NULL;
		reorderedVideoFrames.enqueue( blendedPicture( a, b, moment, width, dur ) );
		lastFrame.set( a );
		videoResampler.advance( true );
	}
	// the lowest picture is the one above the next moments
	if ( !frames.isEmpty() ) {
		blendNext = frames.takeFirst();
		while ( !frames.isEmpty() )
			delete frames.takeLast();
		if ( backwardEof || done ) {
			delete blendNext;
			blendNext = NULL;
		}
	}
	blendMoment = lastMoment;
}



void InputFF::emitBlended()
{
	if ( !blendCur ) {
		eofVideo = true;
		return;
	}
	double dur = (decoder->doYadif > FFDecoder::Yadif1X) ? blendCur->profile.getVideoFrameDuration() / 2.0 : blendCur->profile.getVideoFrameDuration();
	double width = videoResampler.outputDuration;
	double moment = videoResampler.outputPts + width / 2;
	// the pictures around the moment
	for ( ;; ) {
		if ( !blendNext && !blendEof ) {
			Frame *n = new Frame();
			mmiIncrement();
			n->mmi = mmi;
			n->mmiProvider = mmiProvider;
			if ( decoder->decodeVideo( n ) )
				blendNext = n;
			else {
				delete n;
				blendEof = true;
			}
		}
		if ( blendNext && blendNext->pts() <= moment ) {
			delete blendCur;
			blendCur = blendNext;
			blendNext = NULL;
			lastFrame.set( blendCur );
			continue;
		}
		break;
	}
	// the end of the file: the last picture is shown for as long as it lasts
	if ( !blendNext && moment >= blendCur->pts() + dur ) {
		eofVideo = true;
		return;
	}

	Frame *f = blendedPicture( blendCur, blendNext, moment, width, dur );
	reorderedVideoFrames.enqueue( f );
	videoResampler.advance( false );
}



void InputFF::resample( Frame *f )
{
	double duration = (decoder->doYadif > FFDecoder::Yadif1X) ? f->profile.getVideoFrameDuration() / 2.0 : f->profile.getVideoFrameDuration();
	double delta = ( f->pts() + duration ) - ( videoResampler.outputPts + videoResampler.outputDuration );
	/*if ( outProfile.getVideoFrameRate() == inProfile.getVideoFrameRate() ) { // no resampling
		videoFrames.enqueue( f );
	}
	else*/ if ( delta >= videoResampler.outputDuration ) {
		// this frame will be duplicated (delta / videoResampler.outputDuration) times
		//printf("duplicate, delta=%f, f->pts=%f, outputPts=%f\n", delta, f->pts(), videoResampler.outputPts);
		// add some to delta to prevent subduplicate
		videoResampler.setRepeat( f->pts(), videoResampler.repeatCount( delta, false ) );
		reorderedVideoFrames.enqueue( f );
		videoResampler.advance( false );
	}
	else if ( delta <= -videoResampler.outputDuration ) {
		// skip
		//printf("skip frame delta=%f, f->pts=%f, outputPts=%f\n", delta, f->pts(), videoResampler.outputPts);
		delete f;
	}
	else {
		reorderedVideoFrames.enqueue( f );
		videoResampler.advance( false );
	}
}



void InputFF::resampleBackward( Frame *f )
{
	double duration = (decoder->doYadif > FFDecoder::Yadif1X) ? f->profile.getVideoFrameDuration() / 2.0 : f->profile.getVideoFrameDuration();
	double delta = ( videoResampler.outputPts - videoResampler.outputDuration ) - ( f->pts() - duration );
	if ( delta >= videoResampler.outputDuration ) {
		// this frame will be duplicated (delta / videoResampler.outputDuration) times
		//printf("duplicate, delta=%f, f->pts=%f, outputPts=%f\n", delta, f->pts(), videoResampler.outputPts);
		// add some to delta to prevent subduplicate
		videoResampler.setRepeat( f->pts(), videoResampler.repeatCount( delta, true ) );
		reorderedVideoFrames.enqueue( f );
		videoResampler.advance( true );
	}
	else if ( delta <= -videoResampler.outputDuration ) {
		// skip
		//printf("skip frame delta=%f, f->pts=%f, outputPts=%f\n", delta, f->pts(), videoResampler.outputPts);
		delete f;
	}
	else {
		reorderedVideoFrames.enqueue( f );
		videoResampler.advance( true );
	}
}



Frame* InputFF::getVideoFrame()
{
	SemaphoreLocker sem( semaphore );

	if ( !decoder->haveVideo ) {
		return NULL;
	}

	while ( reorderedVideoFrames.queueEmpty() ) {
		if ( eofVideo ) {
			if ( lastFrame.valid() ) {
				Frame *f = new Frame();
				lastFrame.get( f );
				//if ( sourceName.endsWith(".MOD") )
					//f->profile.setVideoSAR( 1024.0/704.0 );
				return f;
			}
			return NULL;
		}
		usleep( 1000 );
	}

	Frame *f = reorderedVideoFrames.dequeue();
	//if ( sourceName.endsWith(".MOD") )
		//f->profile.setVideoSAR( 1024.0/704.0 );
	return f;
}



void InputFF::resetVarispeed( double p )
{
	varispeed.reset( timing, p, !playBackward, outProfile.getAudioSampleRate(), outProfile.getAudioChannels(),
		outProfile.getAudioFormat() == Profile::SAMPLE_FMT_32F );
}



Frame* InputFF::getAudioFrame( int nSamples )
{
	SemaphoreLocker sem( semaphore );

	if ( !decoder->haveAudio ) {
		return NULL;
	}

	if ( timed ) {
		// the sound of the file at its own speed is there: it is read at the one of the clip
		Frame *f = new Frame();
		f->setAudioFrame( outProfile.getAudioChannels(), outProfile.getAudioSampleRate(), Profile::bytesPerChannel( &outProfile ), nSamples, audioFrameList.readPts() );
		int n = varispeed.read( f->data(), nSamples,
			[this]( uint8_t *dst, int max ) { return audioFrameList.readSome( dst, max ); },
			[this]() { return eofAudio && !audioFrameList.readable( 1 ); } );
		if ( !n ) {
			delete f;
			return NULL;
		}
		f->audioReversed = speed < 0 ? !playBackward : playBackward;
		return f;
	}

	Frame *f = new Frame();

	while ( !audioFrameList.readable( nSamples ) ) {
		if ( eofAudio ) {
			// the last samples may have come between the two tests: all there is to read is less than asked, or it is read as before
			if ( audioFrameList.readable( nSamples ) )
				continue;
			f->setAudioFrame( outProfile.getAudioChannels(), outProfile.getAudioSampleRate(), Profile::bytesPerChannel( &outProfile ), nSamples, audioFrameList.readPts() );
			int n = audioFrameList.readUpTo( f->data(), nSamples );
			if ( !n ) {
				delete f;
				return NULL;
			}
			// complete with silence
			memset( f->data() + ( n * audioFrameList.getBytesPerSample() ), 0, (nSamples - n) * audioFrameList.getBytesPerSample() );
			f->audioReversed = speed < 0 ? !playBackward : playBackward;
			return f;
		}
		//qDebug() << "wait audio";
		usleep( 1000 );
	}

	f->setAudioFrame( outProfile.getAudioChannels(), outProfile.getAudioSampleRate(), Profile::bytesPerChannel( &outProfile ), nSamples, audioFrameList.readPts() );
	audioFrameList.read( f->data(), nSamples );
	f->audioReversed = speed < 0 ? !playBackward : playBackward;

	return f;
}
