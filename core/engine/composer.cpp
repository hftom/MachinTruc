#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTime>

#include <movit/init.h>
#include <movit/resample_effect.h>

#include "engine/composer.h"


#ifndef Q_OS_UNIX
std::string MyShaderReader::readFile(const std::string &name)
{
	QString data;
	QFile file(QString(":/movit_shaders/movit_win_shaders/%1").arg(QString::fromStdString(name)));
	
	if(file.open(QIODevice::ReadOnly)) {
    	data = file.readAll();
		file.close();
	}

	return data.toStdString();
}
#endif



Composer::Composer( Sampler *samp, PlaybackBuffer *pb )
	: playBackward( false ),
	running( false ),
	playing( false ),
	stopQueued( false ),
	oneShot( false ),
	oneShotSound( false ),
	soundAhead( false ),
	skipFrame( 0 ),
	msgNow( ItcMsg::RENDERSTOP ),
	hiddenContext( NULL ),
	composerFence( NULL ),
	movitPool( NULL ),
	sampler( samp ),
	playbackBuffer( pb ),
	audioSampleDelta( 0 )
{
	outputResize = QSize(0, 0);
}



Composer::~Composer()
{
	running = false;
	wait();
}



bool Composer::setSharedContext( QGLWidget *shared )
{
	hiddenContext = shared;
	hiddenContext->makeCurrent();

	glClearColor( 0.0f, 0.0f, 0.0f, 0.0f );

	int maxTextureSize;
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
	qDebug() << "MAX_TEXTURE_SIZE : " << maxTextureSize;
	
#ifdef Q_OS_UNIX
	std::string shaderDir = MOVIT_SHADERDIR;
	MovitDebugLevel movitDebug = MOVIT_DEBUG_ON;
	// in an AppImage the shaders of movit travel with the program: the system may not have them
	QString appDir = qEnvironmentVariable( "APPDIR" );
	if ( !appDir.isEmpty() && QDir( appDir + "/usr/share/movit" ).exists() ) {
		shaderDir = QString( appDir + "/usr/share/movit" ).toStdString();
		// and the user does not want the shaders written to the current folder
		movitDebug = MOVIT_DEBUG_OFF;
	}
	qDebug() << "MOVIT_SHADERDIR : " << QString::fromStdString( shaderDir );
	if (!init_movit( shaderDir, movitDebug )) {
		return false;
	}
#else
	if (!init_movit( "", new MyShaderReader(), MOVIT_DEBUG_OFF )) {
		return false;
	}
#endif
	
	movitPool = new ResourcePool( 100, 300 << 20, 100 );

	hiddenContext->doneCurrent();
	hiddenContext->context()->moveToThread( this );
	
	running = true;
	start();
	
	return true;
}



void Composer::discardFrame( int n )
{
	// The late pictures are told by an event, which can arrive after the playback has stopped, or an export has begun: what is
	// not to catch up is not counted, so that no count is left for the next picture asked for.
	if ( n > 0 && skipAllowed() )
		skipFrame += n;
}



bool Composer::skipAllowed() const
{
	return playing && !oneShot && !sampler->getMetronom()->isRenderMode();
}



// Playing, or asked to: the request goes by a message, which the thread of the composer takes a little later, and
// whoever asks must not take the playback for stopped meanwhile (a step would run while the metronom does).
bool Composer::isPlaying()
{
	if ( playing || msgNow == ItcMsg::RENDERPLAY || msgNow == ItcMsg::RENDERSETPLAYBACKBUFFER )
		return true;
	QMutexLocker ml( &itcMutex );
	for ( int i = 0; i < itcMsgList.count(); ++i ) {
		if ( itcMsgList.at( i ).msgType == ItcMsg::RENDERPLAY || itcMsgList.at( i ).msgType == ItcMsg::RENDERSETPLAYBACKBUFFER )
			return true;
	}
	return false;
}



void Composer::play( bool b, bool backward )
{
	if ( b ) {
		sampler->getMetronom()->play( b, backward );
		itcMutex.lock();
		itcMsgList.append( ItcMsg( ItcMsg::RENDERPLAY ) );
		itcMutex.unlock();
		playing = true;
	}
	else {
		itcMutex.lock();
		itcMsgList.append( ItcMsg( ItcMsg::RENDERSTOP ) );
		stopQueued = true;
		itcMutex.unlock();
		// Also until the message is taken: reaching the end stops the playback too,
		// and a message left behind would stop the next one.
		while ( isRunning() && (playing || stopQueued) )
			usleep( 1000 );
	}
}



void Composer::setPlaybackBuffer( bool backward )
{
	itcMutex.lock();
	itcMsgList.append( ItcMsg( backward ) );
	itcMutex.unlock();
}



void Composer::seekTo( double p, bool backward, bool seek, bool sound )
{
	itcMutex.lock();
	// remove previously queued RENDERSEEK msg ...
	while ( !itcMsgList.isEmpty() ) {
		if ( itcMsgList.last().msgType != ItcMsg::RENDERSEEK )
			break;
		itcMsgList.takeLast();
	}
	// ... and add this one
	itcMsgList.append( ItcMsg( p, backward, seek, sound ) );
	itcMutex.unlock();
}



void Composer::frameByFrame()
{
	itcMutex.lock();
	// remove previously queued RENDERFRAMEBYFRAME msg ...
	while ( !itcMsgList.isEmpty() ) {
		if ( itcMsgList.last().msgType != ItcMsg::RENDERFRAMEBYFRAME )
			break;
		itcMsgList.takeLast();
	}
	// ... and add this one
	itcMsgList.append( ItcMsg( ItcMsg::RENDERFRAMEBYFRAME ) );
	itcMutex.unlock();
}



void Composer::frameByFrameSetPlaybackBuffer( bool backward )
{
	itcMutex.lock();
	itcMsgList.append( ItcMsg( ItcMsg::RENDERFRAMEBYFRAMESETPLAYBACKBUFFER, backward ) );
	itcMutex.unlock();
}



void Composer::skipBy( int step )
{
	itcMutex.lock();
	// remove previously queued RENDERSKIPBY msg ...
	while ( !itcMsgList.isEmpty() ) {
		if ( itcMsgList.last().msgType != ItcMsg::RENDERSKIPBY )
			break;
		itcMsgList.takeLast();
	}
	// ... and add this one
	itcMsgList.append( ItcMsg( ItcMsg::RENDERSKIPBY, step ) );
	itcMutex.unlock();
}



void Composer::updateFrame()
{
	itcMutex.lock();
	// remove previously queued RENDERUPDATE msg ...
	while ( !itcMsgList.isEmpty() ) {
		if ( itcMsgList.last().msgType != ItcMsg::RENDERUPDATE )
			break;
		itcMsgList.takeLast();
	}
	// ... and add this one
	itcMsgList.append( ItcMsg( ItcMsg::RENDERUPDATE ) );
	itcMutex.unlock();
}


// of the sound heard where the playhead is moved to
#define SCRUBLENGTH (MICROSECOND / 5)

#define PROCESSWAITINPUT 0
#define PROCESSCONTINUE 1
#define PROCESSEND 2
#define PROCESSONESHOTVIDEO 3

void Composer::run()
{
	int ret;
	Frame *f = NULL;
	ItcMsg lastMsg( ItcMsg::RENDERSTOP );

	hiddenContext->makeCurrent();

	while ( running ) {
		msgNow = lastMsg.msgType;
		itcMutex.lock();
		if ( !itcMsgList.isEmpty() ) {
			lastMsg = itcMsgList.takeFirst();
			// as the message is taken, so that isPlaying never sees a gap between the queue and this
			msgNow = lastMsg.msgType;
			if ( lastMsg.msgType == ItcMsg::RENDERSTOP )
				stopQueued = false;
			itcMutex.unlock();
			// going on from the frame shown: the inputs have to come back to it
			if ( soundAhead && (lastMsg.msgType == ItcMsg::RENDERPLAY || lastMsg.msgType == ItcMsg::RENDERFRAMEBYFRAME) ) {
				sampler->fromComposerSeekTo( sampler->currentPTS(), sampler->isPlayingBackward() );
				soundAhead = false;
			}
		}
		else
			itcMutex.unlock();

		switch ( lastMsg.msgType ) {
			case ItcMsg::RENDERPLAY: {
				ret = process( &f );
				if ( ret == PROCESSEND ) {
					if ( sampler->getMetronom()->isRenderMode() && !sampler->isPlayingBackward() )
						finishAudio();
					while ( !sampler->getMetronom()->videoFrames.queueEmpty() ) {
						usleep( 5000 );
					}
					lastMsg.msgType = ItcMsg::RENDERSTOP;
					break;
				}
				else if ( ret == PROCESSWAITINPUT )
					usleep( 1000 );
				break;
			}
			case ItcMsg::RENDERSETPLAYBACKBUFFER: {
				double pts = sampler->fromComposerSetPlaybackBuffer( lastMsg.backward );
				sampler->fromComposerSeekTo( pts, lastMsg.backward, false );
				soundAhead = false;
				sampler->getMetronom()->play( true, lastMsg.backward );
				playing = true;
				skipFrame = 0;
				audioSampleDelta = 0;
				lastMsg.msgType = ItcMsg::RENDERPLAY;
				break;
			}
			case ItcMsg::RENDERFRAMEBYFRAMESETPLAYBACKBUFFER: {
				double pts = sampler->fromComposerSetPlaybackBuffer( lastMsg.backward );
				sampler->fromComposerSeekTo( pts, lastMsg.backward, false );
				runOneShot( f, false, false );
				lastMsg.msgType = ItcMsg::RENDERSTOP;
				break;
			}
			case ItcMsg::RENDERFRAMEBYFRAME: {
				bool shown = false;
				Metronom *m = sampler->getMetronom();
				// the first picture which was composed for the display, if there is one (the metronom takes them too)
				while ( !shown && (f = m->videoFrames.dequeue()) ) {
					if ( f->type() == Frame::GLTEXTURE ) {
						emit newFrame( f );
						shown = true;
					}
					else
						sampler->fromComposerReleaseVideoFrame( f );
				}
				// a step by the wheel or the arrows is silent: the piece of sound of each
				// one, repeated at the pace of the wheel, is a stutter
				if ( !shown ) {
					runOneShot( f, false );
				}
				lastMsg.msgType = ItcMsg::RENDERSTOP;
				break;
			}
			case ItcMsg::RENDERSKIPBY: {
				f = sampler->getMetronom()->getLastFrame();
				if ( f ) {
					sampler->fromComposerSeekTo( f->pts() + (f->profile.getVideoFrameDuration() * lastMsg.step) );
					runOneShot( f, false );
				}
				lastMsg.msgType = ItcMsg::RENDERSTOP;
				break;
			}
			case ItcMsg::RENDERSEEK: {
				sampler->fromComposerSeekTo( lastMsg.pts, lastMsg.backward, lastMsg.seek );
				runOneShot( f, lastMsg.sound );
				lastMsg.msgType = ItcMsg::RENDERSTOP;
				break;
			}
			case ItcMsg::RENDERUPDATE: {
				f = sampler->getMetronom()->getAndLockLastFrame();
				Frame *dst = sampler->getMetronom()->freeVideoFrames.dequeue();
				// What is shown may come from the timeline left, not yet replaced by the picture of the new one:
				// drawing it again would go back to its position.
				if ( f && dst && !sampler->fromComposerIsOtherScene( f ) ) {
					dst->sample = new ProjectSample();
					dst->sample->copyVideoSample( f->sample );
					// the frame comes from the free ones, with the profile of its last use: the one of the picture it replaces,
					// which gives the duration of a picture to what follows (a step, a skip, a seek after it)
					dst->setVideoFrame( f );
					if ( sampler->fromComposerUpdateFrame( dst ) ) {
						sampler->getMetronom()->unlockLastFrame();
						// at the time of the picture on screen: the playback position is ahead of it, by what was composed and not shown
						RenderContext rc = mainContext();
						rc.pts = dst->pts();
						movitRender( dst, true, rc );
						if ( dst->fence() )
							glClientWaitSync( dst->fence()->fence(), 0, GL_TIMEOUT_IGNORED );
						dst->isDuplicate = true;
						emit newFrame( dst );
					}
					else {
						sampler->getMetronom()->unlockLastFrame();
						dst->release();
						sampler->fromComposerSeekTo( f->pts() );
						f = NULL;
						runOneShot( f );
					}
				}
				else {
					sampler->getMetronom()->unlockLastFrame();
					if ( dst )
						dst->release();
				}
				lastMsg.msgType = ItcMsg::RENDERSTOP;
				break;
			}
			default: {
				if ( playing ) {
					sampler->getMetronom()->play( false );
					playing = false;
					emit paused( true );
					skipFrame = 0;
					audioSampleDelta = 0;
				}
				usleep( 1000 );
			}
		}
	}

	hiddenContext->doneCurrent();
	hiddenContext->context()->moveToThread( qApp->thread() );
}



void Composer::runOneShot( Frame *f, bool sound, bool more )
{
	oneShot = true;
	oneShotSound = sound;
	oneShotAudio.clear();
	soundAhead = false;
	int ret = process( &f );
	oneShot = false;
	if ( (ret == PROCESSONESHOTVIDEO) && f ) {
		if ( f->fence() )
			glClientWaitSync( f->fence()->fence(), 0, GL_TIMEOUT_IGNORED );
		emit newFrame( f );
	}
	// after the picture, which must not wait for it
	if ( !oneShotAudio.isEmpty() ) {
		if ( more )
			composeMoreSound();
		sampler->getMetronom()->scrubSound( oneShotAudio, sampler->getProfile() );
	}
}



// What follows the frame shown, a single frame being too short to be recognized
void Composer::composeMoreSound()
{
	Profile profile = sampler->getProfile();
	double duration = profile.getVideoFrameDuration();
	int bps = profile.getAudioChannels() * profile.bytesPerChannel( &profile );
	int nSamples = qRound( profile.getAudioSampleRate() * duration / MICROSECOND );

	for ( int i = qRound( SCRUBLENGTH / duration ); i > 1; --i ) {
		double pts = sampler->currentPTSAudio();
		if ( pts < 0 || sampler->currentSceneDuration() - pts < duration / 2.0 )
			break;
		sampler->prepareInputs();
		Frame *dsta = sampler->getMetronom()->freeAudioFrames.dequeue();
		if ( !dsta )
			break;
		if ( !renderAudioFrame( dsta, nSamples ) ) {
			dsta->release();
			break;
		}
		oneShotAudio.append( (const char*)dsta->data(), dsta->audioSamples() * bps );
		// not kept in the history of what was shown
		dsta->release();
		sampler->shiftCurrentPTSAudio();
		soundAhead = true;
	}
}



// The samples of the sound which go with the next picture: whole numbers, the rest being carried to the next ones.
int Composer::nextAudioSamples( const Profile &projectProfile )
{
	double ns = projectProfile.getAudioSampleRate() * projectProfile.getVideoFrameDuration() / MICROSECOND;
	int nSamples = ns;
	audioSampleDelta += (ns - nSamples);
	if ( audioSampleDelta >= 1. ) {
		nSamples += 1;
		audioSampleDelta -= 1.;
	}
	return nSamples;
}



// The sound is composed at its own pace, with the free frames it finds: when the pictures have reached the end of the scene it can be
// behind them, and the sound of an export would end a few pictures too soon. What is left is composed here.
void Composer::finishAudio()
{
	Profile projectProfile = sampler->getProfile();
	double end = sampler->currentSceneDuration();
	double half = projectProfile.getVideoFrameDuration() / 2.0;
	// a frame which does not come free in a few seconds is not coming
	int waited = 0;
	while ( running && sampler->currentPTSAudio() < end - half && waited < 5000 ) {
		Frame *dsta = sampler->getMetronom()->freeAudioFrames.dequeue();
		if ( !dsta ) {
			usleep( 1000 );
			++waited;
			continue;
		}
		waited = 0;
		if ( !renderAudioFrame( dsta, nextAudioSamples( projectProfile ) ) ) {
			dsta->release();
			break;
		}
		dsta->setPts( sampler->currentPTSAudio() );
		sampler->getMetronom()->audioFrames.enqueue( dsta );
		sampler->shiftCurrentPTSAudio();
	}
}



int Composer::process( Frame **frame )
{
	Frame *dst, *dsta;
	bool video = false;
	int ret = PROCESSWAITINPUT;

	Profile projectProfile = sampler->getProfile();

	if ( sampler->sceneEndReached() )
		return PROCESSEND;

	if ( oneShot)
		sampler->prepareInputs();

	if ( (dst = sampler->getMetronom()->freeVideoFrames.dequeue()) ) {
		if ( !renderVideoFrame( dst ) ) {
			dst->release();
			dst = NULL;
		}
		else {
			dst->setPts( sampler->currentPTS() );
			video = true;
		}
		ret = PROCESSCONTINUE;
	}

	int nSamples = nextAudioSamples( projectProfile );

	if ( (dsta = sampler->getMetronom()->freeAudioFrames.dequeue()) ) {
		if ( !renderAudioFrame( dsta, nSamples ) ) {
			dsta->release();
			dsta = NULL;
		}
		else {
			if ( oneShot ) {
				if ( oneShotSound ) {
					oneShotAudio.append( (const char*)dsta->data(), dsta->audioSamples()
						* projectProfile.getAudioChannels() * projectProfile.bytesPerChannel( &projectProfile ) );
				}
				playbackBuffer->releasedAudioFrame( dsta );
			}
			else {
				dsta->setPts( sampler->currentPTSAudio() );
				sampler->getMetronom()->audioFrames.enqueue( dsta );
			}
			sampler->shiftCurrentPTSAudio();
			ret = PROCESSCONTINUE;
		}
	}

	if ( video ) {
		sampler->shiftCurrentPTS();
	}

	if ( !oneShot && ret == PROCESSCONTINUE )
		sampler->prepareInputs();

	if ( video ) {
		if ( oneShot ) {
			ret = PROCESSONESHOTVIDEO;
			*frame = dst;
		}
		else {
			sampler->getMetronom()->videoFrames.enqueue( dst );
		}
	}

	return ret;
}



void Composer:: waitFence()
{
	if ( composerFence ) {
		glClientWaitSync( composerFence->fence(), 0, GL_TIMEOUT_IGNORED );
		composerFence->setFree();
		composerFence = NULL;
	}
}



bool Composer::renderVideoFrame( Frame *dst )
{
	int i = 0;
	sampler->getVideoTracks( dst );
	if ( !getNextFrame( dst, i ) ) {
		Profile projectProfile = sampler->getProfile();
		int w = projectProfile.getVideoWidth();
		int h = projectProfile.getVideoHeight();
		if (outputResize.width() > 0) {
			w = outputResize.width();
			h = outputResize.height();
		}

		if ( skipFrame > 0 && skipAllowed() ) {
			//qDebug() << "skipFrame" << sampler->currentPTS();
			--skipFrame;
			dst->setVideoFrame( Frame::NONE, w, h, projectProfile.getVideoSAR(),
								false, false, sampler->currentPTS(), projectProfile.getVideoFrameDuration() );
			return true;
		}

		// make black
		dst->setVideoFrame( Frame::GLTEXTURE, w, h, projectProfile.getVideoSAR(),
							false, false, sampler->currentPTS(), projectProfile.getVideoFrameDuration() );
		waitFence();
		if ( !gl.black( dst ) )
			return false;
		dst->glWidth = dst->profile.getVideoWidth();
		dst->glHeight = dst->profile.getVideoHeight();
		dst->glSAR = dst->profile.getVideoSAR();
		dst->setFence( gl.getFence() );
		composerFence = gl.getFence();
		glFlush();
		return true;
	}

	if ( skipFrame > 0 && skipAllowed() ) {
		Frame *f;
		bool skip = true;
		for ( int i = 0 ; i < dst->sample->frames.count(); ++i) {
			if ( (f = dst->sample->frames[i]->frame) ) {
				if ( f->mmi == 0 ) {
					skip = false;
					break;
				}
			}
		}
		if ( skip ) {
			//qDebug() << "skipFrame" << sampler->currentPTS();
			--skipFrame;
			Profile projectProfile = sampler->getProfile();
			int w = projectProfile.getVideoWidth();
			int h = projectProfile.getVideoHeight();
			if (outputResize.width() > 0) {
				w = outputResize.width();
				h = outputResize.height();
			}
			dst->setVideoFrame( Frame::NONE, w, h, projectProfile.getVideoSAR(),
								false, false, sampler->currentPTS(), projectProfile.getVideoFrameDuration() );
			return true;
		}
	}

	movitRender( dst, false, mainContext() );

	return true;
}



Frame* Composer::renderTimeline( Scene *scene, ScenePlayer *player, MovitChain &chain, double pts, bool backward )
{
	Profile profile = scene->getProfile();
	Frame *dst = new Frame();
	player->pts = player->ptsAudio = pts;
	sampler->getVideoTracks( dst, scene, player, backward, false );

	int i = 0;
	if ( !getNextFrame( dst, i ) ) {
		// nothing there: transparent
		dst->setVideoFrame( Frame::GLTEXTURE, profile.getVideoWidth(), profile.getVideoHeight(), profile.getVideoSAR(),
							false, false, pts, profile.getVideoFrameDuration() );
		if ( !gl.black( dst ) ) {
			delete dst;
			return NULL;
		}
		dst->glWidth = dst->profile.getVideoWidth();
		dst->glHeight = dst->profile.getVideoHeight();
		dst->glSAR = dst->profile.getVideoSAR();
	}
	else {
		RenderContext rc;
		rc.chain = &chain;
		rc.profile = profile;
		rc.pts = pts;
		rc.nested = true;
		movitRender( dst, false, rc );
	}
	// the rows of a texture go upward, those of a picture downward
	dst->setOrientation( 3 );
	// the pictures of its clips are not needed any more
	delete dst->sample;
	dst->sample = NULL;
	return dst;
}



Frame* Composer::renderTimelineAudio( Scene *scene, ScenePlayer *player, int nSamples, double pts, bool backward )
{
	AudioContext ac;
	ac.scene = scene;
	ac.player = player;
	ac.profile = scene->getProfile();
	ac.pts = pts;
	ac.backward = backward;
	ac.nested = true;
	player->ptsAudio = pts;

	Frame *dst = new Frame();
	if ( !renderAudioFrame( dst, nSamples, ac ) ) {
		delete dst;
		return NULL;
	}
	// the sounds of its clips are not needed any more
	delete dst->sample;
	dst->sample = NULL;
	// what comes from the inputs going backward is turned already
	dst->audioReversed = backward;
	return dst;
}



void Composer::movitFrameDescriptor( QString prefix, Frame *f, QList< QSharedPointer<GLFilter> > *filters, QStringList &desc, Profile *projectProfile, const RenderContext &rc )
{
	double pts = rc.pts;
	f->paddingAuto = f->resizeAuto = f->sarAuto = false;
	f->editing = !rc.nested && !playing && outputResize.width() <= 0;
	f->glWidth = f->profile.getVideoWidth();
	f->glHeight = f->profile.getVideoHeight();
	f->glSAR = f->profile.getVideoSAR();

	desc.append( prefix + MovitInput::getDescriptor( f ) );

	// correct orientation
	if ( f->orientation() ) {
		desc.append( prefix + orientationFilter.getDescriptor( pts, f, projectProfile ) );
	}
	
	// A source is shown as it is. The timeline, and the demonstrations which show
	// what an effect does there, fill the picture of the project.
	bool asProject = rc.nested || !sampler->previewMode() || sampler->checkerShown();

	// normalize SAR
	if ( asProject ) {
		if ( fabs( 1.0 - f->glSAR ) > 1e-3 ) {
			desc.append( prefix + GLNormalizeSAR().getDescriptor( pts, f, projectProfile ) );
			f->sarAuto = true;
		}
	}

	for ( int k = 0; k < filters->count(); ++k ) {
		desc.append( prefix + filters->at(k)->getDescriptor( pts, f, projectProfile ) );
	}

	// resize to match destination aspect ratio and/or output size
	if ( asProject ) {
		if ( fabs( projectProfile->getVideoSAR() - f->glSAR ) > 1e-3
			|| f->glWidth > projectProfile->getVideoWidth()
			|| f->glHeight > projectProfile->getVideoHeight()
			|| ( f->glWidth != projectProfile->getVideoWidth() &&
			f->glHeight != projectProfile->getVideoHeight() ) )
		{
			desc.append( prefix + resizeFilter.getDescriptor( pts, f, projectProfile ) );
			f->resizeAuto = true;
		}
	}

	// padding
	if ( asProject ) {
		if ( f->glWidth != projectProfile->getVideoWidth() || f->glHeight != projectProfile->getVideoHeight() ) {
			desc.append( prefix + paddingFilter.getDescriptor( pts, f, projectProfile ) );
			f->paddingAuto = true;
		}
	}
}



Effect* Composer::movitFrameBuild( Frame *f, QList< QSharedPointer<GLFilter> > *filters, MovitBranch **newBranch, MovitChain &movitChain )
{
	Effect *current = NULL;

	MovitInput *in = new MovitInput();
	MovitBranch *branch = new MovitBranch( in );
	*newBranch = branch;
	movitChain.branches.append( branch );
	current = movitChain.chain->add_input( in->getMovitInput( f ) );

	// correct orientation
	if ( f->orientation() ) {
		GLOrientation *orient = new GLOrientation();
		orient->setOrientation( f->orientation() );
		QList<Effect*> el = orient->getMovitEffects();
		branch->filters.append( new MovitFilter( el, orient ) );
		for ( int l = 0; l < el.count(); ++l )
			current = movitChain.chain->add_effect( el.at( l ) );
	}
	
	// normalize SAR
	if ( f->sarAuto ) {
		GLNormalizeSAR *norm = new GLNormalizeSAR();
		QList<Effect*> el = norm->getMovitEffects();
		branch->filters.append( new MovitFilter( el, norm ) );
		for ( int l = 0; l < el.count(); ++l )
			current = movitChain.chain->add_effect( el.at( l ) );
	}

	// apply filters
	for ( int k = 0; k < filters->count(); ++k ) {
		QList<Effect*> el = filters->at(k)->getMovitEffects();
		branch->filters.append( new MovitFilter( el ) );
		for ( int l = 0; l < el.count(); ++l )
			current = movitChain.chain->add_effect( el.at( l ) );
	}

	// auto resize to match destination aspect ratio
	if ( f->resizeAuto ) {
		GLResize *resize = new GLResize();
		QList<Effect*> el = resize->getMovitEffects();
		branch->filters.append( new MovitFilter( el, resize ) );
		for ( int l = 0; l < el.count(); ++l )
			current = movitChain.chain->add_effect( el.at( l ) );
	}

	// padding
	if ( f->paddingAuto ) {
		GLPadding *padding = new GLPadding();
		QList<Effect*> el = padding->getMovitEffects();
		branch->filters.append( new MovitFilter( el, padding ) );
		for ( int l = 0; l < el.count(); ++l )
			current = movitChain.chain->add_effect( el.at( l ) );
	}

	return current;
}



void Composer::movitRender( Frame *dst, bool update, const RenderContext &rc )
{
	int i, j, start=0;
	Frame *f;
	//QTime time;
	//time.start();

	Profile projectProfile = rc.profile;
	MovitChain &movitChain = *rc.chain;

	// find the lowest frame to process
	for ( j = 0 ; j < dst->sample->frames.count(); ++j ) {
		if ( (f = dst->sample->frames[j]->frame) ) {
			start = j;
			break;
		}
	}

	// build a "description" of the required chain
	// processing frames from bottom to top
	i = start;
	double pts = rc.pts;
	QStringList currentDescriptor;
	int ow = projectProfile.getVideoWidth();
	int oh = projectProfile.getVideoHeight();
	while ( (f = getNextFrame( dst, i )) ) {
		FrameSample *sample = dst->sample->frames[i - 1];
		// input and filters
		movitFrameDescriptor( "-", f, &sample->videoFilters, currentDescriptor, &projectProfile, rc );
		// transition
		if ( sample->transitionFrame.frame && !sample->transitionFrame.videoTransitionFilter.isNull() ) {
			// filters applied on first transition frame, if any
			currentDescriptor.append( "--" + sample->transitionFrame.videoTransitionFilter->getDescriptorFirst( pts, f, &projectProfile ) );
			movitFrameDescriptor( "->", sample->transitionFrame.frame, &sample->transitionFrame.videoFilters, currentDescriptor, &projectProfile, rc );
			// filters applied on second transition frame, if any
			currentDescriptor.append( "-->" + sample->transitionFrame.videoTransitionFilter->getDescriptorSecond( pts, sample->transitionFrame.frame, &projectProfile ) );
			currentDescriptor.append( "-<" + sample->transitionFrame.videoTransitionFilter->getDescriptor( pts, sample->transitionFrame.frame, &projectProfile ) );
		}
		// overlay
		if ( (i - 1) > start )
			currentDescriptor.append( overlayFilter.getDescriptor( pts, f, &projectProfile ) );
		ow = f->glWidth;
		oh = f->glHeight;
	}
	// background
	GLFilter *background = (!rc.nested && sampler->checkerShown()) ? (GLFilter*)&checkerBackground : (GLFilter*)&movitBackground;
	currentDescriptor.append( background->getDescriptor( pts, NULL, &projectProfile ) );
	// output
	if (!rc.nested && outputResize.width() > 0) {
		currentDescriptor.append( QString("Resized output %1 %2").arg( outputResize.width() ).arg( outputResize.height() ) );
	}
	else {
		currentDescriptor.append( QString("OUTPUT %1 %2").arg( ow ).arg( oh ) );
	}

	// rebuild the chain if neccessary
	if ( currentDescriptor !=  movitChain.descriptor ) {
		for ( int k = 0; k < currentDescriptor.count(); k++ )
			printf("%s\n", currentDescriptor[k].toLocal8Bit().data());
		movitChain.descriptor = currentDescriptor;
		movitChain.reset();
		movitChain.chain = new EffectChain( projectProfile.getVideoSAR() * projectProfile.getVideoWidth(), projectProfile.getVideoHeight(), movitPool );

		i = start;
		Effect *last, *current = NULL;

		while ( (f = getNextFrame( dst, i )) ) {
			last = current;
			// input and filters
			MovitBranch *branch;
			FrameSample *sample = dst->sample->frames[i - 1];
			current = movitFrameBuild( f, &sample->videoFilters, &branch, movitChain );
			// transition
			if ( sample->transitionFrame.frame && !sample->transitionFrame.videoTransitionFilter.isNull() ) {
				QList<Effect*> el = sample->transitionFrame.videoTransitionFilter->getMovitEffects();

				// filters applied on first transition frame, if any
				QList<Effect*> first = sample->transitionFrame.videoTransitionFilter->getMovitEffectsFirst();
				for ( int l = 0; l < first.count(); ++l )
					current = movitChain.chain->add_effect( first.at( l ) );

				MovitBranch *branchTrans;
				Effect *currentTrans = movitFrameBuild( sample->transitionFrame.frame, &sample->transitionFrame.videoFilters, &branchTrans, movitChain );
				// filters applied on second transition frame, if any
				QList<Effect*> second = sample->transitionFrame.videoTransitionFilter->getMovitEffectsSecond();
				for ( int l = 0; l < second.count(); ++l )
					currentTrans = movitChain.chain->add_effect( second.at( l ) );

				MovitFilter *transitionFilter = new MovitFilter( el );
				transitionFilter->first = first;
				transitionFilter->second = second;
				branchTrans->filters.append( transitionFilter );
				for ( int l = 0; l < el.count(); ++l )
					current = movitChain.chain->add_effect( el.at( l ), current, currentTrans );
			}
			// overlay
			if ( last ) {
				GLOverlay *overlay = new GLOverlay();
				QList<Effect*> el = overlay->getMovitEffects();
				branch->overlay = new MovitFilter( el, overlay );
				for ( int l = 0; l < el.count(); ++l )
					current = movitChain.chain->add_effect( el.at( l ), last, current );
			}
		}
		// background
		QList<Effect*> el = background->getMovitEffects();
		movitChain.chain->add_effect( el[0] );
		// output resizer
		if (!rc.nested && outputResize.width() > 0) {
			Effect *e = new ResampleEffect();
			e->set_int( "width", outputResize.width() )
			&& e->set_int( "height", outputResize.height() );
			movitChain.chain->add_effect( e );
		}
		// output
		movitChain.chain->set_dither_bits( 8 );
		ImageFormat output_format;
		output_format.color_space = COLORSPACE_sRGB;
		output_format.gamma_curve = GAMMA_REC_709;
		movitChain.chain->add_output( output_format, OUTPUT_ALPHA_FORMAT_POSTMULTIPLIED );
		//movitChain.chain->set_intermediate_format( GL_SRGB8_ALPHA8 );
		movitChain.chain->finalize();
	}

	// update inputs data and filters parameters
	i = start, j = 0;
	int w = projectProfile.getVideoWidth();
	int h = projectProfile.getVideoHeight();
	while ( (f = getNextFrame( dst, i )) ) {
		f->glWidth = f->profile.getVideoWidth();
		f->glHeight = f->profile.getVideoHeight();
		f->glSAR = f->profile.getVideoSAR();
		f->glOVD = 0;
		f->glOVDTransformList.clear();

		// input and filters
		MovitBranch *branch = movitChain.branches[ j++ ];
		// a pattern of the preview may begin later than its first moment
		branch->input->process( f, f->type() == Frame::GLSL && !rc.nested ? pts + sampler->previewPatternTime() : pts, &gl );
		int vf = 0;
		FrameSample *sample = dst->sample->frames[i - 1];
		for ( int k = 0; k < branch->filters.count(); ++k ) {
			if ( !branch->filters[k]->filter )
				sample->videoFilters[vf++]->process( branch->filters[k]->effects, pts, f, &projectProfile );
			else
				branch->filters[k]->filter->process( branch->filters[k]->effects, pts, f, &projectProfile );
		}
		// transition
		if ( sample->transitionFrame.frame && !sample->transitionFrame.videoTransitionFilter.isNull() ) {
			sample->transitionFrame.frame->glWidth = sample->transitionFrame.frame->profile.getVideoWidth();
			sample->transitionFrame.frame->glHeight = sample->transitionFrame.frame->profile.getVideoHeight();
			sample->transitionFrame.frame->glSAR = sample->transitionFrame.frame->profile.getVideoSAR();
			MovitBranch *branchTrans = movitChain.branches[ j++ ];
			branchTrans->input->process( sample->transitionFrame.frame, pts, &gl );
			int tvf = 0;
			int k;
			for ( k = 0; k < branchTrans->filters.count() - 1; ++k ) {
				if ( !branchTrans->filters[k]->filter )
					sample->transitionFrame.videoFilters[tvf++]->process( branchTrans->filters[k]->effects, pts, sample->transitionFrame.frame, &projectProfile );
				else
					branchTrans->filters[k]->filter->process( branchTrans->filters[k]->effects, pts, sample->transitionFrame.frame, &projectProfile );
			}
			sample->transitionFrame.videoTransitionFilter->useMovitEffects( branchTrans->filters[k]->first, branchTrans->filters[k]->second );
			sample->transitionFrame.videoTransitionFilter->process( branchTrans->filters[k]->effects, pts, f, sample->transitionFrame.frame, &projectProfile );
		}
		// overlay
		if ( branch->overlay && branch->overlay->filter )
			branch->overlay->filter->process( branch->overlay->effects, pts, f, f, &projectProfile );

		w = f->glWidth;
		h = f->glHeight;
	}

	// render
	if ( !rc.nested )
		waitFence();
	// output resizer
	if (!rc.nested && outputResize.width() > 0) {
		w = outputResize.width();
		h = outputResize.height();
	}
	FBO *fbo = gl.getFBO( w, h, GL_RGBA );
	movitChain.chain->render_to_fbo( fbo->fbo(), w, h );

	dst->glWidth = w;
	dst->glHeight = h;
	dst->glSAR = projectProfile.getVideoSAR();
	if ( !update ) {
		dst->setVideoFrame( Frame::GLTEXTURE, w, h, dst->glSAR,
						projectProfile.getVideoInterlaced(), projectProfile.getVideoTopFieldFirst(),
						pts, projectProfile.getVideoFrameDuration() );
	}
	dst->setFBO( fbo );
	if ( !rc.nested ) {
		dst->setFence( gl.getFence() );
		composerFence = gl.getFence();
	}
	glFlush();

	//qDebug() << "elapsed" << time.elapsed();
}



Buffer* Composer::processAudioFrame( FrameSample *sample, int nsamples, int bitsPerSample, Profile *profile )
{
	Buffer *buf1 = NULL;
	if ( sample->frame ) {
		// filters
		buf1 = BufferPool::globalInstance()->getBuffer( nsamples * bitsPerSample );
		AudioCopy ac;
		ac.process( sample->frame, sample->frame->getBuffer(), buf1, profile );
		for ( int k = 0; k < sample->audioFilters.count(); ++k )
			sample->audioFilters[k]->process( sample->frame, buf1, buf1, profile );
	}
	// transition
	if ( !sample->transitionFrame.audioTransitionFilter.isNull() ) {
		Buffer *buf2 = NULL;
		if ( sample->transitionFrame.frame ) {
			buf2 = BufferPool::globalInstance()->getBuffer( nsamples * bitsPerSample );
			AudioCopy ac;
			ac.process( sample->transitionFrame.frame, sample->transitionFrame.frame->getBuffer(), buf2, profile );
			for ( int k = 0; k < sample->transitionFrame.audioFilters.count(); ++k )
				sample->transitionFrame.audioFilters[k]->process( sample->transitionFrame.frame, buf2, buf2, profile );
		}
		sample->transitionFrame.audioTransitionFilter->process( sample->frame, buf1, sample->transitionFrame.frame, buf2, buf2 ? buf2 : buf1, profile );
		if ( buf2 ) {
			if ( buf1 )
				BufferPool::globalInstance()->releaseBuffer( buf1 );
			return buf2;
		}
		else
			return buf1;
	}

	return buf1;
}



template <class T>
void Composer::duckTracks( QList<T> &tracks, int nSamples, Profile *profile, double pts )
{
	bool needed = false;
	for ( int i = 0; i < tracks.count(); ++i )
		needed |= tracks.at(i).ducker != NULL;
	if ( !needed )
		return;

	// duckers listen to the tracks which are not ducked themselves
	int channels = profile->getAudioChannels();
	std::vector<float> key( nSamples * channels, 0.0f );
	for ( int i = 0; i < tracks.count(); ++i ) {
		if ( tracks.at(i).ducker )
			continue;
		const float *data = (const float*)tracks.at(i).buffer->data();
		for ( int k = 0; k < nSamples * channels; ++k )
			key[k] += data[k];
	}
	for ( int i = 0; i < tracks.count(); ++i ) {
		if ( tracks.at(i).ducker )
			tracks.at(i).ducker->duck( (float*)tracks.at(i).buffer->data(), key.data(), nSamples, channels, profile->getAudioSampleRate(), pts );
	}
}



bool Composer::renderAudioFrame( Frame *dst, int nSamples )
{
	AudioContext ac;
	ac.scene = NULL;
	ac.player = NULL;
	ac.profile = sampler->getProfile();
	ac.pts = sampler->currentPTSAudio();
	ac.backward = false;
	ac.nested = false;
	return renderAudioFrame( dst, nSamples, ac );
}



bool Composer::renderAudioFrame( Frame *dst, int nSamples, const AudioContext &ac )
{
	int i = 0;
	FrameSample *sample;

	Profile profile = ac.profile;
	int bps = profile.getAudioChannels() * profile.bytesPerChannel( &profile );

	if ( ac.nested )
		sampler->getAudioTracks( dst, nSamples, ac.scene, ac.player, ac.backward, false );
	else
		sampler->getAudioTracks( dst, nSamples );
	if ( !getNextAudioFrame( dst, i ) ) {
		// make silence
		dst->setAudioFrame( profile.getAudioChannels(), profile.getAudioSampleRate(), profile.bytesPerChannel( &profile ), nSamples, ac.pts );
		memset( dst->data(), 0, nSamples * bps );
		return true;
	}

	// process each track
	struct Track {
		Frame *frame;
		Buffer *buffer;
		AudioDucker *ducker;
	};
	QList<Track> tracks;
	i = 0;
	while ( getNextAudioFrame( dst, i ) ) {
		sample = dst->sample->frames[i - 1];
		Track t;
		t.frame = sample->frame ? sample->frame : sample->transitionFrame.frame;
		if ( tracks.isEmpty() )
			nSamples = t.frame->audioSamples();
		t.buffer = processAudioFrame( sample, nSamples, bps, &profile );
		if ( !t.buffer )
			continue;
		t.ducker = NULL;
		QList< QSharedPointer<AudioFilter> > filters = sample->audioFilters + sample->transitionFrame.audioFilters;
		for ( int k = 0; k < filters.count() && !t.ducker; ++k )
			t.ducker = dynamic_cast<AudioDucker*>( filters[k].data() );
		tracks.append( t );
	}
	if ( tracks.isEmpty() ) {
		dst->setAudioFrame( profile.getAudioChannels(), profile.getAudioSampleRate(), profile.bytesPerChannel( &profile ), nSamples, ac.pts );
		memset( dst->data(), 0, nSamples * bps );
		return true;
	}

	if ( profile.getAudioFormat() == Profile::SAMPLE_FMT_32F )
		duckTracks( tracks, nSamples, &profile, ac.pts );

	// mix
	Frame *f = tracks.at(0).frame;
	dst->setAudioFrame( f->profile.getAudioChannels(), f->profile.getAudioSampleRate(), f->profile.bytesPerChannel( &f->profile ), nSamples, f->pts() );
	memcpy( dst->data(), tracks.at(0).buffer->data(), nSamples * bps );
	AudioMix am;
	for ( int k = 1; k < tracks.count(); ++k )
		am.process( tracks.at(k).frame, tracks.at(k).buffer, dst, dst->getBuffer(), dst->getBuffer(), &profile );
	for ( int k = 0; k < tracks.count(); ++k )
		BufferPool::globalInstance()->releaseBuffer( tracks.at(k).buffer );

	// the limiter is the one of the output
	if ( !ac.nested && profile.getAudioFormat() == Profile::SAMPLE_FMT_32F )
		limiter.process( (float*)dst->data(), nSamples, profile.getAudioChannels(), profile.getAudioSampleRate(), ac.pts );

	return true;
}



Frame* Composer::getNextFrame( Frame *dst, int &track )
{
	Frame *f;

	while ( track < dst->sample->frames.count() ) {
		if ( ( f = dst->sample->frames[track++]->frame ) ) {
			return f;
		}
	}

	return NULL;
}



bool Composer::getNextAudioFrame( Frame *dst, int &track )
{
	while ( track < dst->sample->frames.count() ) {
		if ( dst->sample->frames[track]->frame || dst->sample->frames[track]->transitionFrame.frame ) {
			++track;
			return true;
		}
		++track;
	}

	return false;
}
