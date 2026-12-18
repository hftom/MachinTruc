// kate: tab-indent on; indent-width 4; mixedindent off; indent-mode cstyle; remove-trailing-space on;

#include "output/common_ff.h"

#include <QApplication>

#include "engine/metronom.h"

#include <QOpenGLFramebufferObject>

// 1 frame in composer
// 1 in opengl
// 1 in metronom::runShow
// 1 in display
// less than 2 would freeze the app.
#define NUMOUTPUTFRAMES 10



static const int NSPS = 5;
static const int slowPlaybackSpeed[NSPS][2] = {
	{ 1, 1 }, // 1
	{ 7, 8 }, // 0.875
	{ 3, 4 }, // 0.75
	{ 1, 2 }, // 0.5
	{ 1, 4 }, // 0.25
};

static const int NFPS = 10;
static const int fastPlaybackSpeed[NFPS][2] = {
	{ 1, 1 }, // 1
	{ 9, 8 }, // 1.125
	{ 5, 4 }, // 1.25
	{ 11, 8 }, // 1.375
	{ 3, 2 }, // 1.5
	{ 7, 4 }, // 1.75
	{ 2, 1 }, // 2
	{ 3, 1 }, // 3
	{ 4, 1 }, // 4
	{ 8, 1 }, // 8
};



// ---------------------------------------------------------------------------
// SwsWorker : conversion RGB→YUV420P dans un thread séparé
// ---------------------------------------------------------------------------

SwsWorker::SwsWorker( MQueue<RgbItem*> *pending, MQueue<Frame*> *encode )
	: running( false ), pendingRgb( pending ), encodeVideoFrames( encode ) {}

SwsWorker::~SwsWorker()
{
	running = false;
	wait();
}

void SwsWorker::run()
{
	struct SwsContext *swsCtx = NULL;
	RgbItem *item;

	// Boucle principale : tourne tant que running == true
	while ( running ) {
		if ( (item = pendingRgb->dequeue()) ) {
			int w = item->w, h = item->h;

			if ( !swsCtx ) {
				swsCtx = sws_getContext( w, h, AV_PIX_FMT_RGB24,
										 w, h, AV_PIX_FMT_YUV420P,
										 0, NULL, NULL, NULL );
				const int *coefs = sws_getCoefficients( isHighDefinition( w, h ) ? SWS_CS_ITU709 : SWS_CS_ITU601 );
				sws_setColorspaceDetails( swsCtx, coefs, 1, coefs, 0, 0, 0, 0 );
			}

			item->frame->setVideoFrame( Frame::YUV420P, w, h,
										item->frame->profile.getVideoSAR(),
										item->frame->profile.getVideoInterlaced(),
										item->frame->profile.getVideoTopFieldFirst(),
										item->frame->pts(),
										item->frame->profile.getVideoFrameDuration() );

			const uint8_t * const src[4] = { item->rgbData, NULL, NULL, NULL };
			const int srcStride[4] = { w * 3, 0, 0, 0 };
			uint8_t *dst[4] = { item->frame->data(),
								item->frame->data() + w * h,
								item->frame->data() + w * h * 5 / 4 };
			const int dstStride[4] = { w, w / 2, w / 2 };

			sws_scale( swsCtx, src, srcStride, 0, h, dst, dstStride );

			av_free( item->rgbData );
			encodeVideoFrames->enqueue( item->frame );
			delete item;
		}
		else
			usleep( 1000 );
	}

	// Drain : traitement des items restants après l'arrêt du thread GL
	while ( (item = pendingRgb->dequeue()) ) {
		if ( swsCtx ) {
			int w = item->w, h = item->h;
			item->frame->setVideoFrame( Frame::YUV420P, w, h,
										item->frame->profile.getVideoSAR(),
										item->frame->profile.getVideoInterlaced(),
										item->frame->profile.getVideoTopFieldFirst(),
										item->frame->pts(),
										item->frame->profile.getVideoFrameDuration() );
			const uint8_t * const src[4] = { item->rgbData, NULL, NULL, NULL };
			const int srcStride[4] = { w * 3, 0, 0, 0 };
			uint8_t *dst[4] = { item->frame->data(),
								item->frame->data() + w * h,
								item->frame->data() + w * h * 5 / 4 };
			const int dstStride[4] = { w, w / 2, w / 2 };
			sws_scale( swsCtx, src, srcStride, 0, h, dst, dstStride );
			encodeVideoFrames->enqueue( item->frame );
		}
		av_free( item->rgbData );
		delete item;
	}

	if ( swsCtx )
		sws_freeContext( swsCtx );
}



// ---------------------------------------------------------------------------

Metronom::Metronom( PlaybackBuffer *pb )
	: speed( 0 ),
	playBackward( false ),
	running( false ),
	sclock( 0 ),
	videoLate( 0 ),
	playbackBuffer( pb ),
	fencesContext( NULL ),
	renderMode( false ),
	lastFrame( NULL )
{
	for ( int i = 0; i < NUMOUTPUTFRAMES; ++i ) {
		freeVideoFrames.enqueue( new Frame( &freeVideoFrames ) );
		freeAudioFrames.enqueue( new Frame( &freeAudioFrames ) );
	}

	ao.setReadCallback( (void*)readData, (void*)this );
	ao.setPlaybackBuffer( playbackBuffer );
	//ao.go();
}



Metronom::~Metronom()
{
}



void Metronom::setSharedContext( GLWorkContext *shared )
{
	fencesContext = shared;
#if QT_VERSION >= 0x050000
	fencesContext->moveContextToThread( this );
#endif
}



void Metronom::setLastFrame( Frame *f )
{
	QMutexLocker ml( &lastFrameMutex );
	if ( lastFrame && lastFrame != f ) {
		if ( lastFrame->isDuplicate )
			lastFrame->release();
		else
			playbackBuffer->releasedVideoFrame( lastFrame );
	}
	lastFrame = f;
	emit currentFramePts( f->pts() );
}



Frame* Metronom::getLastFrame()
{
	QMutexLocker ml( &lastFrameMutex );
	return (lastFrame) ? lastFrame : NULL;
}



Frame* Metronom::getAndLockLastFrame()
{
	lastFrameMutex.lock();
	return lastFrame;
}



void Metronom::unlockLastFrame()
{
	lastFrameMutex.unlock();
}



void Metronom::scrubSound( const QByteArray &sound, const Profile &profile )
{
	if ( renderMode )
		return;
	ao.scrub( (const uint8_t*)sound.constData(), sound.size(),
		profile.getAudioFormat() == Profile::SAMPLE_FMT_32F, profile.getAudioChannels() );
}



void Metronom::flush()
{
	Frame *f;
	while ( (f = encodeVideoFrames.dequeue()) )
		f->release();
	while ( (f = videoFrames.dequeue()) )
		playbackBuffer->releasedVideoFrame( f );
	while ( (f = audioFrames.dequeue()) )
		playbackBuffer->releasedAudioFrame( f );
	// make sure all queued frames are shown
	// Not the input: flush() is called by the handler of a move of the mouse (a handle of the
	// video), the next moves would come here, each one running this again, painting between.
	static bool inside = false;
	if ( !inside ) {
		inside = true;
		qApp->processEvents( QEventLoop::ExcludeUserInputEvents );
		inside = false;
	}
}



void Metronom::setRenderMode( bool b )
{
	renderMode = b;
}



void Metronom::play( bool b, bool backward )
{
	if ( b ) {
		playBackward = backward;
		speed = 0;
		sclock = videoLate = 0;
		running = true;
		if ( !renderMode )
			ao.go();
		start();
		emit osdTimer( true );
	}
	else {
		running = false;
		ao.stop();
		wait();
		emit osdMessage( "", 0 );
		emit osdTimer( false );
	}
}



void Metronom::changeSpeed( int s )
{
	if ( !isRunning() )
		return;
	speed = qMax( qMin( speed + s, NFPS - 1 ), 1 - NSPS  );
	double d;
	if ( speed >= 0 )
		d = (double)fastPlaybackSpeed[speed][0] / (double)fastPlaybackSpeed[speed][1];
	else
		d = (double)slowPlaybackSpeed[-speed][0] / (double)slowPlaybackSpeed[-speed][1];
	emit osdMessage( QString( "Speed: %1" ).arg( d, 0, 'g', 4 ), (speed == 0) ? 1 : 0 );
}



void Metronom::readData( Frame **data, double time, void *userdata )
{
	Metronom *m = (Metronom*)userdata;
	Frame *f;
	int waitVideo = 0;

	if ( (f = m->audioFrames.dequeue()) ) {
		m->clockMutex.lock();
		if ( m->videoLate > 0 ) {
			waitVideo = m->videoLate;
			time += waitVideo;
			m->videoLate = 0;
		}
		if ( m->playBackward )
			m->sclock = time + f->pts();
		else
			m->sclock = time - f->pts();
		m->clockMutex.unlock();
		if ( waitVideo ) {
			qDebug() << "videoLate" << waitVideo;
			usleep( waitVideo );
			waitVideo = 0;
		}

		int speed = m->speed;
		if ( speed != 0 ) {
			int sampleSize = f->profile.getAudioChannels() * Profile::bytesPerChannel(&f->profile);
			int offset, keep;
			Buffer *buffer = NULL;
			uint8_t *buf = f->data();
			uint8_t *dst = buf;
			if ( speed > 0 ) {
				offset = fastPlaybackSpeed[speed][0];
				keep = fastPlaybackSpeed[speed][1];
			}
			else {
				offset = slowPlaybackSpeed[-speed][0];
				keep = slowPlaybackSpeed[-speed][1];
				int size = f->audioSamples() * keep / offset + 1;
				size *= sampleSize;
				buffer = BufferPool::globalInstance()->getBuffer( size );
				dst = buffer->data();
			}
			int chunkSize = sampleSize * keep;
			uint8_t *end = buf + sampleSize * f->audioSamples();
			int nSamples = 0;
			// faster, the sound is moved in its own buffer: the ranges can overlap
			while ( buf + chunkSize < end ) {
				memmove( dst, buf, chunkSize );
				dst += chunkSize;
				buf += sampleSize * offset;
				nSamples += keep;
			}
			if ( buf < end ) {
				memmove( dst, buf, end - buf );
				nSamples += (end - buf) / sampleSize;
			}
			if ( buffer ) {
				f->setSharedBuffer( buffer );
				BufferPool::globalInstance()->releaseBuffer( buffer );
			}
			f->setAudioSamples( nSamples );
		}
		*data = f;
	}
}



void Metronom::run()
{
	fencesContext->makeCurrent();

	if ( renderMode ) {
		runRender();
		// nothing more for the encoder, which must not wait for what is not coming
		emit renderEnded();
	}
	else
		runShow();

	fencesContext->doneCurrent();
}



void Metronom::runRender()
{
	Frame *f;
	QOpenGLFramebufferObject *fb = NULL;
	// Double PBO : pbo[pboIndex] reçoit le DMA courant,
	// pbo[1-pboIndex] contient le DMA de la frame précédente (déjà terminé).
	GLuint pbo[2] = { 0, 0 };
	int pboIndex = 0;
	Frame *pendingFrame = NULL;

	// File intermédiaire GL → SwsWorker
	MQueue<RgbItem*> pendingRgbFrames;
	SwsWorker swsWorker( &pendingRgbFrames, &encodeVideoFrames );
	swsWorker.running = true;
	swsWorker.start();

	while ( running ) {
		if ( (f = videoFrames.dequeue()) ) {
			// a picture which was not made (it was to be dropped): nothing to encode, and nothing to read
			if ( !f->fbo() ) {
				f->release();
				continue;
			}
			int w = f->profile.getVideoWidth();
			int h = f->profile.getVideoHeight();
			if ( !pbo[0] ) {
				fb = new QOpenGLFramebufferObject( w, h );
				glViewport( 0, 0, w, h );
				glMatrixMode( GL_PROJECTION );
				glLoadIdentity();
				glOrtho( 0.0, w, 0.0, h, -1.0, 1.0 );
				glMatrixMode( GL_MODELVIEW );
				glEnable( GL_TEXTURE_2D );
				glActiveTexture( GL_TEXTURE0 );

				glGenBuffers(2, pbo);
				for ( int i = 0; i < 2; ++i ) {
					glBindBuffer(GL_PIXEL_PACK_BUFFER_ARB, pbo[i]);
					glBufferData(GL_PIXEL_PACK_BUFFER_ARB, w * h * 3 + 32, NULL, GL_STREAM_READ);
				}
				glBindBuffer(GL_PIXEL_PACK_BUFFER_ARB, 0);
			}

			if ( f->fence() )
				glClientWaitSync( f->fence()->fence(), 0, GL_TIMEOUT_IGNORED );

			// 1. Blit la texture de la frame courante dans le FBO
			fb->bind();
			glBindTexture( GL_TEXTURE_2D, f->fbo()->texture() );
			glBegin( GL_QUADS );
				glTexCoord2f( 0, 1 ); glVertex3f( 0, 0, 0.);
				glTexCoord2f( 0, 0 ); glVertex3f( 0, h, 0.);
				glTexCoord2f( 1, 0 ); glVertex3f( w, h, 0.);
				glTexCoord2f( 1, 1 ); glVertex3f( w, 0, 0.);
			glEnd();
			glPixelStorei( GL_PACK_ALIGNMENT, 1 );

			// 2. Lance le DMA GPU→RAM de la frame courante (asynchrone)
			glBindBuffer(GL_PIXEL_PACK_BUFFER_ARB, pbo[pboIndex]);
			glReadPixels( 0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, BUFFER_OFFSET(0) );
			fb->release();

			// 3. Map le PBO de la frame précédente (DMA déjà terminé),
			//    copie en RAM et libère immédiatement le PBO — sws_scale délégué au SwsWorker.
			if ( pendingFrame ) {
				int pw = pendingFrame->profile.getVideoWidth();
				int ph = pendingFrame->profile.getVideoHeight();

				glBindBuffer(GL_PIXEL_PACK_BUFFER_ARB, pbo[1 - pboIndex]);
				uint8_t *rgbData = (uint8_t*)glMapBuffer(GL_PIXEL_PACK_BUFFER_ARB, GL_READ_ONLY);

				if ( rgbData ) {
					RgbItem *item = new RgbItem;
					item->frame   = pendingFrame;
					item->w       = pw;
					item->h       = ph;
					item->rgbData = (uint8_t*)av_malloc( pw * ph * 3 );
					if ( item->rgbData )
						memcpy( item->rgbData, rgbData, pw * ph * 3 );
					glUnmapBuffer(GL_PIXEL_PACK_BUFFER_ARB);

					if ( item->rgbData )
						pendingRgbFrames.enqueue( item );
					else {
						// the picture is lost, but not its buffers: without them the composer runs out of free frames
						pendingFrame->release();
						delete item;
					}
				}
				else {
					glUnmapBuffer(GL_PIXEL_PACK_BUFFER_ARB);
					pendingFrame->release();
				}

				glBindBuffer(GL_PIXEL_PACK_BUFFER_ARB, 0);
			}

			pendingFrame = f;
			pboIndex ^= 1;
		}
		else
			usleep( 1000 );
	}

	// Flush : envoie la dernière frame au SwsWorker
	if ( pendingFrame && pbo[0] ) {
		int pw = pendingFrame->profile.getVideoWidth();
		int ph = pendingFrame->profile.getVideoHeight();

		glBindBuffer(GL_PIXEL_PACK_BUFFER_ARB, pbo[1 - pboIndex]);
		uint8_t *rgbData = (uint8_t*)glMapBuffer(GL_PIXEL_PACK_BUFFER_ARB, GL_READ_ONLY);
		if ( rgbData ) {
			RgbItem *item = new RgbItem;
			item->frame   = pendingFrame;
			item->w       = pw;
			item->h       = ph;
			item->rgbData = (uint8_t*)av_malloc( pw * ph * 3 );
			if ( item->rgbData ) {
				memcpy( item->rgbData, rgbData, pw * ph * 3 );
				glUnmapBuffer(GL_PIXEL_PACK_BUFFER_ARB);
				pendingRgbFrames.enqueue( item );
			} else {
				glUnmapBuffer(GL_PIXEL_PACK_BUFFER_ARB);
				pendingFrame->release();
				delete item;
			}
		} else {
			glUnmapBuffer(GL_PIXEL_PACK_BUFFER_ARB);
			pendingFrame->release();
		}
		glBindBuffer(GL_PIXEL_PACK_BUFFER_ARB, 0);
	}

	// Arrête le SwsWorker : il vide la queue restante avant de terminer
	swsWorker.running = false;
	swsWorker.wait();

	if ( pbo[0] )
		glDeleteBuffers( 2, pbo );
	if ( fb )
		delete fb;
}



void Metronom::runShow()
{
	Frame *f;
	double lastpts = 0, lastct = 0, ptsDiff;
	int skipped = -1;
	struct timeval tv;
	double sc, ct, t, predict = 0;
	double frameDuration, speedFactor = 1;

	while ( running ) {
		if ( (f = videoFrames.dequeue()) ) {
			bool show = f->type() == Frame::GLTEXTURE;

			if ( playBackward )
				ptsDiff = lastpts - f->pts();
			else
				ptsDiff = f->pts() - lastpts;
			frameDuration = f->profile.getVideoFrameDuration();
			speedFactor = 1;
			if ( speed != 0 ) {
				if ( speed > 0 )
					speedFactor = (double)fastPlaybackSpeed[speed][0] / (double)fastPlaybackSpeed[speed][1];
				else
					speedFactor = (double)slowPlaybackSpeed[-speed][0] / (double)slowPlaybackSpeed[-speed][1];
				ptsDiff /= speedFactor;
				frameDuration /= speedFactor;
			}

			if ( f->fence() )
				glClientWaitSync( f->fence()->fence(), 0, GL_TIMEOUT_IGNORED );

			clockMutex.lock();
			sc = sclock;
			clockMutex.unlock();
			gettimeofday( &tv, NULL );
			ct = tv.tv_sec * MICROSECOND + tv.tv_usec;

			if ( !sc ) {
				if ( lastpts == 0 ) {
					t = ct;
				}
				else {
					t = lastct + ptsDiff;
				}
				lastct = t;
			}
			else {
				if ( playBackward )
					t = sc - f->pts();
				else
					t = sc + f->pts();
				if ( !predict )
					 predict = t;
				else {
					predict += ptsDiff;
					if ( qAbs( predict - t ) < frameDuration * 3 )
						t = predict;
					else
						predict = t;
				}
			}
			lastpts = f->pts();

			if ( t < ct ) {
				if ( (ct - t) > frameDuration && skipped > -1 ) {
					//predict = 0;
					emit discardFrame( 1 );
					if ( ++skipped > MICROSECOND / frameDuration / 4.0 ) {
						clockMutex.lock();
						videoLate = qMin( ct -t, MICROSECOND / 2.0 );
						clockMutex.unlock();
						skipped = -1;
					}
				}
				else {
					skipped = 0;
				}
			}
			else
				skipped = 0;

			if ( show ) {
				t = t - ct;
				if ( t > 0 ) {
					//qDebug() << "sleep:" << t;
					usleep( qMin( t, frameDuration * 3.0 ) );
				}
				emit newFrame( f );
			}
			else
				playbackBuffer->releasedVideoFrame( f );
		}
		else
			usleep( 1000 );
	}
}
