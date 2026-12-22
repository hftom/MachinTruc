#include "engine/composer.h"
#include "engine/filtercollection.h"
#include "engine/sampler.h"

#define MAXINPUTS 20



Sampler::Sampler()
	: playBackward( false ),
	demoShown( false ),
	patternTime( 0 ),
	bufferedPlaybackPts( -1 ),
	composerAhead( false ),
	sliding( false ),
	slideAsked( false ),
	slideSound( false ),
	slidePts( 0 ),
	slideResume( false )
{
	slideResumeTimer.setSingleShot( true );
	slideResumeTimer.setInterval( 150 );
	connect( &slideResumeTimer, SIGNAL(timeout()), this, SLOT(resumeAfterSlide()) );
	metronom = new Metronom( &playbackBuffer );
	composer = new Composer( this, &playbackBuffer );
	connect( composer, SIGNAL(newFrame(Frame*)), this, SIGNAL(newFrame(Frame*)) );
	connect( composer, SIGNAL(paused(bool)), this, SIGNAL(paused(bool)) );
	connect( metronom, SIGNAL(discardFrame(int)), composer, SLOT(discardFrame(int)) );

	Profile prof;

	preview = new Scene( prof );
	preview->tracks.append( new Track() );
	setCurrentScene( preview );

	newProject( prof );
}



Sampler::~Sampler()
{
}



ScenePlayer* Sampler::playerOf( Scene *scene )
{
	ScenePlayer *p = players.value( scene );
	if ( !p ) {
		p = new ScenePlayer( scene );
		players.insert( scene, p );
	}
	return p;
}



void Sampler::deletePlayer( Scene *scene )
{
	delete players.take( scene );
	// what shows a timeline which is going away
	foreach ( InputBase *in, inputs ) {
		if ( in->getType() == InputBase::TIMELINE && static_cast<InputTimeline*>( in )->timeline() == scene )
			static_cast<InputTimeline*>( in )->setTimeline( NULL, composer );
	}
}



void Sampler::setCurrentScene( Scene *scene )
{
	currentScene = scene;
	reading = playerOf( scene );
}



double Sampler::scenePTS( Scene *scene )
{
	return playerOf( scene )->pts;
}



void Sampler::setScenePTS( Scene *scene, double pts )
{
	ScenePlayer *p = playerOf( scene );
	p->pts = p->ptsAudio = pts;
}



bool Sampler::isProjectEmpty()
{
	for ( int i = 0; i < sceneList.count(); ++i ) {
		Scene *s = sceneList[i];
		for ( int j = 0; j < s->tracks.count(); ++j ) {
			if ( s->tracks.at(j)->clipCount() )
				return false;
		}
	}
	return true;
}



bool Sampler::trackRequest( bool rm, int index )
{
	stopComposer();

	bool ok;
	if ( rm )
		ok = timelineScene->removeTrack( index );
	else
		ok = timelineScene->addTrack( index );

	if ( ok )
		updateFrame();
	return ok;
}


bool Sampler::selectTimeline( int index, double leavingPts )
{
	if ( index < 0 || index >= sceneList.count() || sceneList[index] == timelineScene )
		return false;

	stopComposer();
	// The pictures already composed are shown while it is still the one left: none of it is to come after.
	if ( currentScene != preview )
		metronom->flush();

	Scene *leaving = timelineScene;
	// what shows it has its length
	leaving->refreshSource();
	ScenePlayer *left = playerOf( leaving );
	{
		QMutexLocker ml( &leaving->mutex );
		left->pts = left->ptsAudio = leavingPts;
		// its inputs go back to be used by the one shown
		left->releaseInputs();
		left->resetIndexes();
		left->update = true;
	}

	timelineScene = sceneList[index];
	playerOf( timelineScene )->update = true;
	if ( currentScene != preview ) {
		composerAhead = false;
		setCurrentScene( timelineScene );
		requestSeek( currentPTS() );
	}
	return true;
}



Scene* Sampler::addTimeline( int copyOf )
{
	Scene *s = new Scene( sceneList.first()->getProfile() );
	if ( copyOf >= 0 && copyOf < sceneList.count() ) {
		Scene *src = sceneList[copyOf];
		s->setName( src->name() );
		for ( int i = 0; i < src->tracks.count(); ++i ) {
			Track *t = src->tracks.at(i);
			s->tracks.append( new Track() );
			for ( int j = 0; j < t->clipCount(); ++j )
				s->addClip( s->duplicateClip( t->clipAt( j ) ), i );
		}
		if ( src->getZoneIn() >= 0 )
			s->setZoneIn( src->getZoneIn() );
		if ( src->getZoneOut() >= 0 )
			s->setZoneOut( src->getZoneOut() );
	}
	else {
		for ( int i = 0; i < 3; ++i )
			s->tracks.append( new Track() );
	}
	sceneList.append( s );
	return s;
}



QList<Scene*> Sampler::timelinesShowing( Scene *scene )
{
	QList<Scene*> list;
	foreach ( Scene *s, sceneList ) {
		foreach ( Track *t, s->tracks ) {
			for ( int i = 0; i < t->clipCount(); ++i ) {
				if ( t->clipAt( i )->getSource()->getTimeline() == scene && !list.contains( s ) )
					list.append( s );
			}
		}
	}
	return list;
}



bool Sampler::removeTimeline( int index )
{
	if ( sceneList.count() < 2 || index < 0 || index >= sceneList.count() )
		return false;

	Scene *s = sceneList[index];
	if ( s == timelineScene ) {
		selectTimeline( index > 0 ? index - 1 : 1, scenePTS( s ) );
	}
	sceneList.removeAt( index );
	deletePlayer( s );
	delete s;
	return true;
}



void Sampler::newProject( Profile p )
{
	drainScenes();

	QList<Scene*> list;
	Scene *s = new Scene( p );
	s->tracks.append( new Track() );
	s->tracks.append( new Track() );
	s->tracks.append( new Track() );
	list.append( s );

	setSceneList( list );
}



void Sampler::clearAll()
{
	drainScenes();
	preview->drain();
}



void Sampler::drainScenes()
{
	stopComposer();

	for ( int i = 0; i < sceneList.count(); ++i ) {
		sceneList[i]->drain();
	}
}



void Sampler::setSceneList( QList<Scene*> list )
{
	if ( !list.count() )
		return;

	while ( sceneList.count() ) {
		Scene *old = sceneList.takeFirst();
		deletePlayer( old );
		delete old;
	}
	sceneList = list;
	timelineScene = sceneList.first();
	if ( currentScene != preview )
		setCurrentScene( timelineScene );
	preview->drain();
}



// What changing the profile would do to the animations: the keys moved to another frame and the ones merged.
void Sampler::animationKeysToAlign( Profile p, int &moved, int &merged )
{
	moved = merged = 0;
	for ( int i = 0; i < sceneList.count(); ++i ) {
		int m, g;
		sceneList[i]->animationKeysToAlign( p, m, g );
		moved += m;
		merged += g;
	}
}



bool Sampler::setProfile( Profile p )
{
	bool ok = true;

	stopComposer();

	for ( int i = 0; i < sceneList.count(); ++i ) {
		bool b = sceneList[i]->setProfile( p );
		if ( !b )
			ok = false;
		// what shows it follows the project
		sceneList[i]->refreshSource();
	}

	requestSeek( currentPTS() );
	return ok;
}



void Sampler::setOutputResize( QSize size )
{
	composer->setOutputResize( size );
}



void Sampler::switchMode( bool down )
{
	if ( (down ? timelineScene : preview) == currentScene )
		return;

	stopComposer();

	if ( down ) {
		composerAhead = false;
		setCurrentScene( timelineScene );
		rewardPTS();
		// What is left of the preview would move the playhead to its own times,
		// and keep the frames needed to draw the timeline.
		metronom->flush();
		requestSeek( currentPTS() );
	}
	else {
		// the timeline will come back to the picture shown, not to the ones composed ahead
		Frame *last = metronom->getLastFrame();
		if ( last && (composerAhead || !metronom->videoFrames.queueEmpty()) )
			setTimelinePTS( last->pts() + timelineScene->getProfile().getVideoFrameDuration() );
		composerAhead = false;
		setCurrentScene( preview );
		emit modeSwitched();
	}
}



void Sampler::setSourceOverrides( Source *source, int forced, const Profile &values )
{
	stopComposer();
	metronom->flush();
	source->setOverrides( forced, values );
	foreach ( Scene *scene, sceneList + (QList<Scene*>() << preview) ) {
		QMutexLocker ml( &scene->mutex );
		foreach ( Track *t, scene->tracks ) {
			for ( int i = 0; i < t->clipCount(); ++i ) {
				if ( t->clipAt( i )->getSource() == source ) {
					scene->forgetInput( t->clipAt( i ) );
					scene->changed();
				}
			}
		}
	}
	if ( currentScene != preview )
		requestSeek( currentPTS() );
}



void Sampler::setSource( Source *source, double pts )
{
	loadPreview( source );
	requestSeek( pts );
}



void Sampler::setDemo( Source *source, const QList< QSharedPointer<GLFilter> > &filters,
	const QList<PreviewSound> &sounds, double length, double start )
{
	loadPreview( source, length, start );
	demoShown = true;
	Clip *clip = preview->tracks.at(0)->clipAt( 0 );
	foreach ( const QSharedPointer<GLFilter> &filter, filters )
		clip->videoFilters.append( filter );
	for ( int i = 0; i < sounds.count(); ++i ) {
		Source *sound = sounds[i].source;
		// adding a clip locks the scene itself
		preview->mutex.lock();
		preview->addTrack( i + 1 );
		preview->mutex.unlock();
		Clip *c = preview->createClip( sound, 0, sound->getProfile().getStreamStartTime(), clip->length() );
		foreach ( const QSharedPointer<AudioFilter> &filter, sounds[i].filters )
			c->audioFilters.append( filter );
		preview->addClip( c, i + 1 );
	}
	requestSeek( source->getProfile().getStreamStartTime() );
}



void Sampler::setTransitionDemo( Source *a, Source *b, const QString &identifier, double length, double overlap )
{
	double half = ( length - overlap ) / 2.0;
	loadPreview( a, half + overlap );
	demoShown = true;
	// the second one starts before the first one ends: that is a transition
	Clip *second = preview->createClip( b, half, b->getProfile().getStreamStartTime(), half + overlap );
	preview->addClip( second, 0 );
	Transition *t = second->getTransition();
	if ( t ) {
		QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoTransitionFilter( identifier );
		if ( !f.isNull() )
			t->setVideoFilter( f.staticCast<GLFilter>() );
	}
	requestSeek( a->getProfile().getStreamStartTime() );
}



void Sampler::loadPreview( Source *source, double length, double start )
{
	stopComposer();
	metronom->flush();

	preview->drain();
	demoShown = false;
	patternTime = start;
	// the tracks of the sounds of a demonstration
	while ( preview->tracks.count() > 1 && preview->removeTrack( preview->tracks.count() - 1 ) ) {}
	Profile p = source->getProfile();
	p.setAudioSampleRate( DEFAULTSAMPLERATE );
	p.setAudioChannels( DEFAULTCHANNELS );
	p.setAudioLayout( DEFAULTLAYOUT );
	p.setAudioFormat( DEFAULTSAMPLEFORMAT );
	if ( p.getVideoInterlaced() ) {
		p.setVideoFrameRate( p.getVideoFrameRate() * 2.0 );
		p.setVideoFrameDuration( p.getVideoFrameDuration() / 2.0 );
	}
	preview->setProfile( p );
	preview->addClip( preview->createClip( source, 0, p.getStreamStartTime(), length > 0 ? length : p.getStreamDuration() ), 0 );
}



void Sampler::stopComposer()
{
	slideResume = false;
	slideResumeTimer.stop();
	if ( composer->isPlaying() ) {
		composer->play( false );
		emit paused( true );
	}
}



Profile Sampler::getProfile()
{
	return currentScene->getProfile();
}



bool Sampler::setComposerContext( GLWorkContext *shared )
{
	return composer->setSharedContext( shared );
}



void Sampler::setMetronomContext( GLWorkContext *shared )
{
	metronom->setSharedContext( shared );
}



bool Sampler::play( bool b, bool backward )
{
	slideResume = false;
	slideResumeTimer.stop();
	// not before the video widgets are ready
	if ( b && !metronom->hasContext() )
		return false;

	if ( b ) {
		if ( playBackward != backward ) {
			stopComposer();
			metronom->flush();
			composerAhead = false;
			composer->setPlaybackBuffer( backward );
			return b;
		}
		else if ( composer->isPlaying() )
			return false;
		else if ( composerAhead )
			seekAfterShownFrame();
	}

	composer->play( b, backward );
	return b;
}



// The composer works ahead of what is shown: the frames it queued are about to
// be thrown away, it will have to come back to them.
void Sampler::flushQueuedFrames()
{
	if ( !metronom->videoFrames.queueEmpty() )
		composerAhead = true;
	metronom->flush();
}



// The composer seeks in its own thread, later: what is asked now must not be
// overridden by a play() coming before it has done so.
void Sampler::requestSeek( double p, bool backward, bool sound )
{
	composerAhead = false;
	composer->seekTo( p, backward, true, sound );
}



// goes on with the frame following the one on screen
void Sampler::seekAfterShownFrame( bool sound )
{
	Frame *last = metronom->getLastFrame();
	if ( !last ) {
		composerAhead = false;
		return;
	}
	double step = last->profile.getVideoFrameDuration();
	requestSeek( last->pts() + (playBackward ? -step : step), playBackward, sound );
}



void Sampler::slideSeek( double p, bool sound )
{
	// Stopping lets the events in: the moves of the mouse which were waiting are
	// taken in the middle of this one. The last position asked is the one to go to,
	// not the one of the call which comes back last.
	slideAsked = true;
	slidePts = p;
	slideSound = sound;
	if ( sliding )
		return;

	sliding = true;
	bool play = composer->isPlaying() || slideResume;
	while ( slideAsked ) {
		slideAsked = false;
		stopComposer();
		metronom->flush();
		if ( slideAsked )
			continue;
		requestSeek( slidePts, false, slideSound );
	}
	sliding = false;
	// While the playhead moves, it is heard as when stopped. The playback goes on
	// when it stops moving.
	if ( play ) {
		slideResume = true;
		slideResumeTimer.start();
	}
}



void Sampler::resumeAfterSlide()
{
	if ( !slideResume )
		return;
	slideResume = false;
	composer->play( true );
	emit paused( false );
}



void Sampler::wheelSeek( int a )
{
	stopComposer();
	flushQueuedFrames();

	if ( a == 1 || a == -1 ) {
		bool backward = a < 0;
		if ( playBackward != backward ) {
			composerAhead = false;
			composer->frameByFrameSetPlaybackBuffer( backward );
		}
		else if ( composerAhead ) {
			seekAfterShownFrame();
		}
		else {
			composer->frameByFrame();
		}
	}
	else {
		composerAhead = false;
		composer->skipBy( a );
	}
}



void Sampler::updateFrame()
{
	if ( composer->isPlaying() )
		return;

	flushQueuedFrames();
	composer->updateFrame();
}


// called from the composer thread
void Sampler::fromComposerReleaseVideoFrame( Frame *f )
{
	playbackBuffer.releasedVideoFrame( f );
}


// called from the composer thread
bool Sampler::fromComposerUpdateFrame( Frame *f )
{
	if ( updateVideoFrame( f ) ) {
		return true;
	}
	return false;
}


// called from the composer thread
double Sampler::fromComposerSetPlaybackBuffer( bool backward )
{
	Frame *last = metronom->getLastFrame();
	double pts = currentPTS();
	if ( last ) {
		if ( playBackward )
			pts = last->pts() + last->profile.getVideoFrameDuration();
		else
			pts = last->pts() - last->profile.getVideoFrameDuration();
	}
	int bufferedSamples = playbackBuffer.getBuffer( pts, backward );
	if ( bufferedSamples > 0 ) {
		if ( backward )
			bufferedPlaybackPts = pts - ( bufferedSamples * currentScene->getProfile().getVideoFrameDuration() );
		else
			bufferedPlaybackPts = pts + ( bufferedSamples * currentScene->getProfile().getVideoFrameDuration() );
	}
	else
		bufferedPlaybackPts = -1;

	return pts;
}


// called from the composer thread
void Sampler::fromComposerSeekTo( double p, bool backward, bool seek )
{
	if ( p < 0 ) {
		if ( reading->pts == 0 )
			return;
		p = 0;
	}
	{
		// the edits of the scene change the same lists
		QMutexLocker ml( &currentScene->mutex );
		reading->releaseInputs();
		reading->resetIndexes( backward );
	}
	reading->pts = p;
	reading->ptsAudio = p;
	composerAhead = false;

	playBackward = backward;

	if ( seek ) {
		double skipPts = -1;
		if ( metronom->getLastFrame() )
			skipPts = metronom->getLastFrame()->pts();
		playbackBuffer.reset( currentScene->getProfile().getVideoFrameRate() + 1, skipPts );
	}
}



double Sampler::currentSceneDuration()
{
	return currentScene->getDuration();
}



double Sampler::currentTimelineSceneDuration()
{
	return timelineScene->getDuration();
}



bool Sampler::sceneEndReached()
{
	if ( playBackward )
		return currentPTS() < 0;
	return currentSceneDuration() - currentPTS() <  currentScene->getProfile().getVideoFrameDuration() / 2.0;
}



double Sampler::currentPTS()
{
	return reading->pts;
}



double Sampler::currentPTSAudio()
{
	return reading->ptsAudio;
}



void Sampler::shiftCurrentPTS()
{
	if ( playBackward )
		reading->pts -= currentScene->getProfile().getVideoFrameDuration();
	else
		reading->pts += currentScene->getProfile().getVideoFrameDuration();
}



void Sampler::shiftCurrentPTSAudio()
{
	if ( playBackward )
		reading->ptsAudio -= currentScene->getProfile().getVideoFrameDuration();
	else
		reading->ptsAudio += currentScene->getProfile().getVideoFrameDuration();
}



void Sampler::rewardPTS()
{
	reading->pts -= currentScene->getProfile().getVideoFrameDuration();
	if ( reading->pts < 0 )
		reading->pts = 0;
	reading->ptsAudio = reading->pts;
}



InputBase* Sampler::getInput( QString fn, InputBase::InputType type )
{
	InputBase *in = NULL, *candidate = NULL;

	for ( int j = 0; j < inputs.count(); ++j ) {
		in = inputs.at( j );
		if ( !in->isUsed() && in->getType() == type ) {
			if ( in->getSource() == fn )
				return in;
			if ( !candidate )
				candidate = in;
		}
	}

	if ( candidate )
		return candidate;

	switch ( type ) {
		case InputBase::FFMPEG:
			in = new InputFF();
			break;
		case InputBase::GLSL:
			in = new InputGLSL();
			break;
		case InputBase::TIMELINE:
			in = new InputTimeline();
			break;
		case InputBase::IMAGE:
		default:
			in = new InputImage();
			break;
	}
	inputs.append( in );
	return in;
}



InputBase* Sampler::getClipInput( Clip *c, double pts )
{
	return getClipInput( c, pts, currentScene, reading, playBackward );
}



InputBase* Sampler::getClipInput( Clip *c, double pts, Scene *scene, ScenePlayer *player, bool playBackward )
{
	InputBase *in = getInput( c->getSource()->getFileName(), c->getSource()->getType() );
	double speed = c->getSpeed();
	// along a clip which does not go at one speed, the mean one
	double absSpeed = qAbs( c->sourceShift( 1.0 ) );
	bool varies = !c->getTimeMap().isConstant();
	Profile p = c->getProfile();
	Profile cur = scene->getProfile();
	p.setAudioChannels( cur.getAudioChannels() );
	p.setAudioLayout( cur.getAudioLayout() );
	p.setAudioFormat( cur.getAudioFormat() );
	if ( speed != 1 || varies ) {
		p.setVideoFrameRate( cur.getVideoFrameRate() / absSpeed );
		p.setVideoFrameDuration( MICROSECOND / p.getVideoFrameRate() );
		// a clip which does not go at one speed has the sound at the one of the file, which the input then reads as the clip goes
		p.setAudioSampleRate( varies ? cur.getAudioSampleRate() : cur.getAudioSampleRate() / absSpeed );
	}
	else {
		p.setVideoFrameRate( cur.getVideoFrameRate() );
		p.setVideoFrameDuration( cur.getVideoFrameDuration() );
		p.setAudioSampleRate( cur.getAudioSampleRate() );
	}

	double pos;
	if ( playBackward ) {
		if ( speed < 0 ) {
			if ( pts < c->position() + c->length() )
				pos = c->start() + c->sourceSpan( pts - c->position(), c->length() );
			else
				pos = c->start();
		}
		else {
			if ( pts < c->position() + c->length() )
				pos = c->start() + c->sourceSpan( 0, pts - c->position() );
			else
				pos = c->start() + c->sourceLength() - cur.getVideoFrameDuration();
		}
	}
	else {
		if ( speed < 0 ) {
			pos = c->start() + c->sourceLength() - cur.getVideoFrameDuration();
			if ( c->position() < pts )
				pos -= c->sourceSpan( 0, pts - c->position() );
		}
		else {
			pos = c->start();
			if ( c->position() < pts )
				pos += c->sourceSpan( 0, pts - c->position() );
		}
	}
	printf("%f %s cpos:%f, cstart:%f, seek:%f\n", pts, c->sourcePath().toLatin1().data(), c->position(), c->start(), pos);

	in->setSpeed( c->getSpeed() );
	SourceTiming timing;
	timing.map = c->getTimeMap();
	timing.start = c->start();
	timing.length = c->sourceLength();
	timing.frame = cur.getVideoFrameDuration();
	timing.reversed = speed < 0;
	timing.blend = c->speedBlend();
	timing.flow = c->speedFlow();
	in->setSourceTiming( timing );
	if (in->getType() == InputBase::GLSL) {
		p.setVideoWidth(cur.getVideoWidth());
		p.setVideoHeight(cur.getVideoHeight());
		p.setVideoSAR(cur.getVideoSAR());
	}
	if ( in->getType() == InputBase::TIMELINE ) {
		// not itself, nor one which shows this one: it would show itself
		Scene *inside = c->getSource()->getTimeline();
		if ( inside && (inside == scene || inside->shows( scene )) )
			inside = NULL;
		static_cast<InputTimeline*>( in )->setTimeline( inside, composer );
	}
	in->setProfile( c->getProfile(), p );
	in->openSeekPlay( c->sourcePath(), pos, speed < 0 ? !playBackward : playBackward );
	player->setInput( c, in );

	return in;
}



Clip* Sampler::searchCurrentClip( int &i, Track *t, int clipIndex, double pts, double margin )
{
	return searchCurrentClip( i, t, clipIndex, pts, margin, playBackward );
}



Clip* Sampler::searchCurrentClip( int &i, Track *t, int clipIndex, double pts, double margin, bool playBackward )
{
	Clip *c = NULL;

	if ( playBackward ) {
		for ( i = qMin( t->clipCount() - 1, clipIndex + 1 ); i >= 0; --i ) {
			c = t->clipAt( i );
			if ( (c->position() + c->length() - margin) > pts ) {
				if ( (c->position() - margin) <= pts ) {
					// we have one
					break;
				}
				else
					c = NULL;
			}
			else {
				c = NULL;
				break;
			}
		}
	}
	else {
		for ( i = qMax(clipIndex - 1, 0); i < t->clipCount(); ++i ) {
			c = t->clipAt( i );
			if ( (c->position() - margin) <= pts ) {
				if ( (c->position() + c->length() - margin) > pts ) {
					// we have one
					break;
				}
				else
					c = NULL;
			}
			else {
				c = NULL;
				break;
			}
		}
	}

	return c;
}



void Sampler::getVideoTracks( Frame *dst )
{
	getVideoTracks( dst, currentScene, reading, playBackward, true );
}



void Sampler::getVideoTracks( Frame *dst, Scene *scene, ScenePlayer *player, bool playBackward, bool buffered )
{
	int i, j;
	Frame *f;
	Clip *c = NULL;
	InputBase *in = NULL;
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;

	ProjectSample *ps = buffered ? playbackBuffer.getVideoSample( player->pts ) : NULL;
	if ( ps ) {
		dst->sample = ps;
		dst->setPts( player->pts );
		updateVideoFrame( dst );
		return;
	}

	QMutexLocker ml( &scene->mutex );

	if ( dst->sample )
		delete dst->sample;
	dst->sample = new ProjectSample();
	dst->sample->scene = scene;

	for ( j = 0; j < scene->tracks.count(); ++j ) {
		c = NULL;
		Track *t = scene->tracks.at(j);
		if ( player->update )
			player->resetIndexes( t, playBackward );
		// find the clip at player->pts
		c = searchCurrentClip( i, t, player->clipIndex( t ), player->pts, margin, playBackward );
		FrameSample *fs = new FrameSample();
		dst->sample->frames.append( fs );
		if ( c ) {
			player->setClipIndex( t, i );
			if ( !(in = player->input( c )) )
				in = getClipInput( c, player->pts, scene, player, playBackward );
			// the picture of a clip left out is read all the same, its input has to follow the playback
			bool hidden = t->videoMuted() || c->videoMuted();
			f = in->getVideoFrame();
			if ( f && hidden ) {
				delete f;
				f = NULL;
			}
			if ( f ) {
				fs->frame = f;
				fs->videoFilters = c->getSource()->videoFilters.copy();
				fs->videoFilters.append( c->videoFilters.getCurrentFilters( player->pts, margin * 4 ) );
			}
			// Check for transition
			if ( playBackward ? i > 0 : i < t->clipCount() - 1 ) {
				Clip *ct = playBackward ? t->clipAt( i - 1 ) : t->clipAt( i + 1 );
				if ( (ct->position() - margin) <= player->pts && (ct->position() + ct->length() - margin) > player->pts ) {
					if ( !(in = player->input( ct )) )
						in = getClipInput( ct, player->pts, scene, player, playBackward );
					f = in->getVideoFrame();
					// a transition with a picture left out does not show
					if ( f && (hidden || t->videoMuted() || ct->videoMuted()) ) {
						delete f;
						f = NULL;
					}
					if ( f ) {
						if ( !playBackward ) {
							fs->transitionFrame.frame = f;
							fs->transitionFrame.videoFilters = ct->getSource()->videoFilters.copy();
							fs->transitionFrame.videoFilters.append( ct->videoFilters.getCurrentFilters( player->pts, margin * 4 ) );
							Transition *trans;
							if ( (trans = ct->getTransition()) ) {
								if ( ct->position() + trans->length() + margin > player->pts )
									fs->transitionFrame.videoTransitionFilter = trans->getVideoFilter();
							}
						}
						else {
							fs->transitionFrame.frame = fs->frame;
							fs->frame = f;
							fs->transitionFrame.videoFilters = fs->videoFilters;
							fs->videoFilters = ct->getSource()->videoFilters.copy();
							fs->videoFilters.append( ct->videoFilters.getCurrentFilters( player->pts, margin * 4 ) );
							Transition *trans;
							if ( (trans = c->getTransition()) ) {
								if ( c->position() + trans->length() + margin > player->pts )
									fs->transitionFrame.videoTransitionFilter = trans->getVideoFilter();
							}
						}
					}
				}
			}
		}
	}

	player->update = false;
}



int Sampler::updateVideoFrame( Frame *dst )
{
	int i, j;
	Clip *c = NULL;
	int nframes = 0;
	double margin = currentScene->getProfile().getVideoFrameDuration() / 4.0;

	if ( !dst->sample )
		return 0;
	// A timeline shown inside is a texture which is not kept in the copy of the sample: it is made again.
	foreach ( FrameSample *fs, dst->sample->frames ) {
		if ( (fs->frame && fs->frame->type() == Frame::GLTEXTURE)
			|| (fs->transitionFrame.frame && fs->transitionFrame.frame->type() == Frame::GLTEXTURE) )
			return 0;
	}

	QMutexLocker ml( &currentScene->mutex );

	for ( j = 0; j < currentScene->tracks.count(); ++j ) {
		c = NULL;
		Track *t = currentScene->tracks.at(j);
		if ( reading->update )
			return 0;

		// find the clip at dst->pts
		c = searchCurrentClip( i, t, reading->clipIndex( t ), dst->pts(), margin );
		if ( dst->sample->frames.count() - 1 < j ) {
			return 0;
		}
		if ( c && c->getProfile().hasVideo() ) {
			FrameSample *fs = dst->sample->frames.at( j );
			if ( t->videoMuted() || c->videoMuted() ) {
				// left out since the picture was made
				fs->clear();
				continue;
			}
			if ( !fs->frame )
				return 0;
			++nframes;
			fs->clear( false );
			fs->videoFilters = c->getSource()->videoFilters.copy();
			fs->videoFilters.append( c->videoFilters.getCurrentFilters( dst->pts(), margin * 4 ) );
			// Check for transition
			if ( playBackward ? i > 0 : i < t->clipCount() - 1 ) {
				Clip *ct = playBackward ? t->clipAt( i - 1 ) : t->clipAt( i + 1 );
				if ( (ct->position() - margin) <= dst->pts() && (ct->position() + ct->length() - margin) > dst->pts() ) {
					if ( ct->videoMuted() ) {
						// no transition with a picture left out
						fs->transitionFrame.clear( true );
						continue;
					}
					if ( !fs->transitionFrame.frame )
						return 0;
					if ( !playBackward ) {
						fs->transitionFrame.videoFilters = ct->getSource()->videoFilters.copy();
						fs->transitionFrame.videoFilters.append( ct->videoFilters.getCurrentFilters( dst->pts(), margin * 4 ) );
						Transition *trans;
						if ( (trans = ct->getTransition()) ) {
							if ( ct->position() + trans->length() + margin > dst->pts() )
								fs->transitionFrame.videoTransitionFilter = trans->getVideoFilter();
						}
					}
					else {
						fs->transitionFrame.videoFilters = fs->videoFilters;
						fs->videoFilters = ct->getSource()->videoFilters.copy();
						fs->videoFilters.append( ct->videoFilters.getCurrentFilters( dst->pts(), margin * 4 ) );
						Transition *trans;
						if ( (trans = c->getTransition()) ) {
							if ( c->position() + trans->length() + margin > dst->pts() )
								fs->transitionFrame.videoTransitionFilter = trans->getVideoFilter();
						}
					}
				}
			}
		}
	}

	return nframes;
}



// tell the filters working on measures of the file what they are applied to
static void setAnalysisClip( const QList< QSharedPointer<AudioFilter> > &filters, Clip *c )
{
	for ( int i = 0; i < filters.count(); ++i ) {
		AudioAnalyzedFilter *f = dynamic_cast<AudioAnalyzedFilter*>( filters[i].data() );
		if ( f )
			f->setClip( c->sourcePath(), c->start(), c->sourceLength() );
	}
}



int Sampler::requestAudioAnalyses()
{
	int pending = 0;
	for ( int i = 0; i < sceneList.count(); ++i ) {
		for ( int j = 0; j < sceneList[i]->tracks.count(); ++j ) {
			Track *t = sceneList[i]->tracks.at(j);
			for ( int k = 0; k < t->clipCount(); ++k ) {
				Clip *c = t->clipAt( k );
				// not a file
				if ( c->getType() == InputBase::TIMELINE )
					continue;
				QList< QSharedPointer<AudioFilter> > filters = c->audioFilters.copy();
				for ( int l = 0; l < filters.count(); ++l ) {
					if ( dynamic_cast<AudioAnalyzedFilter*>( filters[l].data() )
						&& !AudioAnalysisCache::instance()->get( c->sourcePath() ) )
						++pending;
				}
			}
		}
	}
	return pending;
}



void Sampler::getAudioTracks( Frame *dst, int nSamples )
{
	getAudioTracks( dst, nSamples, currentScene, reading, playBackward, true );
}



void Sampler::getAudioTracks( Frame *dst, int nSamples, Scene *scene, ScenePlayer *player, bool playBackward, bool buffered )
{
	int i, j;
	Frame *f;
	Clip *c = NULL;
	InputBase *in = NULL;
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;

	ProjectSample *ps = buffered ? playbackBuffer.getAudioSample( player->ptsAudio ) : NULL;
	if ( ps ) {
		dst->sample = ps;
		dst->setPts( player->ptsAudio );
		updateAudioFrame( dst );
		return;
	}

	QMutexLocker ml( &scene->mutex );

	if ( dst->sample )
		delete dst->sample;
	dst->sample = new ProjectSample();
	dst->sample->scene = scene;

	for ( j = 0; j < scene->tracks.count(); ++j ) {
		c = NULL;
		Track *t = scene->tracks.at(j);
		if ( player->update )
			player->resetIndexes( t, playBackward );
		// find the clip at player->ptsAudio
		c = searchCurrentClip( i, t, player->clipIndexAudio( t ), player->ptsAudio, margin, playBackward );
		FrameSample *fs = new FrameSample();
		dst->sample->frames.append( fs );
		if ( c ) {
			player->setClipIndexAudio( t, i );
			if ( !(in = player->input( c )) )
				in = getClipInput( c, player->ptsAudio, scene, player, playBackward );
			bool muted = t->audioMuted() || c->audioMuted();
			f = in->getAudioFrame( nSamples );
			// read all the same, its input has to follow the playback
			if ( f && muted ) {
				delete f;
				f = NULL;
			}
			if ( f ) {
				f->setPts( player->ptsAudio );
				fs->frame = f;
				fs->audioFilters = c->getSource()->audioFilters.copy();
				fs->audioFilters.append( c->audioFilters.getCurrentFilters( player->ptsAudio, margin * 4 ) );
				setAnalysisClip( fs->audioFilters, c );
			}
			// Check for transition
			if ( playBackward ? i > 0 : i < t->clipCount() - 1 ) {
				Clip *ct = playBackward ? t->clipAt( i - 1 ) : t->clipAt( i + 1 );
				Transition *trans = playBackward ? c->getTransition() : ct->getTransition();
				if ( trans && (ct->position() - margin) <= player->ptsAudio && (ct->position() + ct->length() - margin) > player->ptsAudio ) {
					if ( !(in = player->input( ct )) )
						in = getClipInput( ct, player->ptsAudio, scene, player, playBackward );
					f = in->getAudioFrame( nSamples );
					if ( f && (muted || t->audioMuted() || ct->audioMuted()) ) {
						delete f;
						f = NULL;
					}
					if ( f )
						f->setPts( player->ptsAudio );
					if ( !playBackward ) {
						fs->transitionFrame.frame = f;
						fs->transitionFrame.audioFilters = ct->getSource()->audioFilters.copy();
						fs->transitionFrame.audioFilters.append( ct->audioFilters.getCurrentFilters( player->ptsAudio, margin * 4 ) );
						setAnalysisClip( fs->transitionFrame.audioFilters, ct );
						if ( ct->position() + trans->length() + margin > player->ptsAudio )
							fs->transitionFrame.audioTransitionFilter = trans->getAudioFilter();
					}
					else {
						fs->transitionFrame.frame = fs->frame;
						fs->frame = f;
						fs->transitionFrame.audioFilters = fs->audioFilters;
						fs->audioFilters = ct->getSource()->audioFilters.copy();
						fs->audioFilters.append( ct->audioFilters.getCurrentFilters( player->ptsAudio, margin * 4 ) );
						setAnalysisClip( fs->audioFilters, ct );
						if ( c->position() + trans->length() + margin > player->ptsAudio )
							fs->transitionFrame.audioTransitionFilter = trans->getAudioFilter();
					}
				}
			}
		}
	}

	player->update = false;
}



void Sampler::updateAudioFrame( Frame *dst )
{
	int i, j;
	Clip *c = NULL;
	double margin = currentScene->getProfile().getVideoFrameDuration() / 4.0;

	if ( !dst->sample )
		return;

	QMutexLocker ml( &currentScene->mutex );

	for ( j = 0; j < currentScene->tracks.count(); ++j ) {
		c = NULL;
		Track *t = currentScene->tracks.at(j);
		if ( reading->update )
			return;
		// find the clip at reading->ptsAudio
		c = searchCurrentClip( i, t, reading->clipIndexAudio( t ), dst->pts(), margin );
		if ( dst->sample->frames.count() - 1 < j ) {
			return;
		}
		if ( c && c->getProfile().hasAudio() ) {
			FrameSample *fs = dst->sample->frames.at( j );
			if ( t->audioMuted() || c->audioMuted() ) {
				fs->clear();
				continue;
			}
			if ( !fs->frame )
				return;
			fs->clear( false );
			fs->audioFilters = c->getSource()->audioFilters.copy();
			fs->audioFilters.append( c->audioFilters.getCurrentFilters( dst->pts(), margin * 4 ) );
			setAnalysisClip( fs->audioFilters, c );
			// Check for transition
			if ( playBackward ? i > 0 : i < t->clipCount() - 1 ) {
				Clip *ct = playBackward ? t->clipAt( i - 1 ) : t->clipAt( i + 1 );
				Transition *trans = playBackward ? c->getTransition() : ct->getTransition();
				if ( trans && (ct->position() - margin) <= dst->pts() && (ct->position() + ct->length() - margin) > dst->pts() ) {
					if ( ct->audioMuted() ) {
						fs->transitionFrame.clear( true );
						continue;
					}
					if ( !playBackward ) {
						fs->transitionFrame.audioFilters = ct->getSource()->audioFilters.copy();
						fs->transitionFrame.audioFilters.append( ct->audioFilters.getCurrentFilters( dst->pts(), margin * 4 ) );
						setAnalysisClip( fs->transitionFrame.audioFilters, ct );
						if ( ct->position() + trans->length() + margin > dst->pts() )
							fs->transitionFrame.audioTransitionFilter = trans->getAudioFilter();
					}
					else {
						fs->transitionFrame.audioFilters = fs->audioFilters;
						fs->audioFilters = ct->getSource()->audioFilters.copy();
						fs->audioFilters.append( ct->audioFilters.getCurrentFilters( dst->pts(), margin * 4 ) );
						setAnalysisClip( fs->audioFilters, ct );
						if ( c->position() + trans->length() + margin > dst->pts() )
							fs->transitionFrame.audioTransitionFilter = trans->getAudioFilter();
					}
				}
			}
		}
	}
}



// What a clip needs is opened before it is read, so that its first picture is not waited for. A timeline shown in a clip is read
// by a player of its own, at the place of its input: its clips are to be prepared in the same way.
void Sampler::prepareInputs()
{
	double minPTS, maxPTS;
	if ( bufferedPlaybackPts != -1 )
		minPTS = maxPTS = bufferedPlaybackPts;
	else if ( reading->pts < reading->ptsAudio ) {
		minPTS = reading->pts;
		maxPTS = reading->ptsAudio;
	}
	else {
		minPTS = reading->ptsAudio;
		maxPTS = reading->pts;
	}

	{
		QMutexLocker ml( &currentScene->mutex );
		prepareInputs( currentScene, reading, reading->pts, minPTS, maxPTS, playBackward, 0 );
	}
	bufferedPlaybackPts = -1;
}



// The inputs of the timeline a clip shows, if it is one, from where its player reads it.
void Sampler::prepareNestedInputs( InputBase *in, int depth )
{
	// a timeline can not show itself, but a chain of them is not a reason to go on without end
	if ( in->getType() != InputBase::TIMELINE || depth >= 8 )
		return;
	InputTimeline *timeline = static_cast<InputTimeline*>( in );
	Scene *inside = timeline->timeline();
	ScenePlayer *player = timeline->scenePlayer();
	if ( !inside || !player )
		return;
	double video = timeline->videoPts(), audio = timeline->audioPts();
	// the lock of the scene shown comes after the one of the scene which shows it, as when it is read
	QMutexLocker ml( &inside->mutex );
	prepareInputs( inside, player, video, qMin( video, audio ), qMax( video, audio ), timeline->isBackward(), depth + 1 );
}



void Sampler::prepareInputs( Scene *scene, ScenePlayer *player, double videoPts, double minPTS, double maxPTS, bool backward, int depth )
{
	if ( backward ) {
		prepareInputsBackward( scene, player, videoPts, minPTS, maxPTS, depth );
		return;
	}

	int i, j;
	Clip *c = NULL;
	InputBase *in = NULL;
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;

	for ( j = 0; j < scene->tracks.count(); ++j ) {
		Track *t = scene->tracks.at(j);
		if ( player->update )
			player->resetIndexes( t, false );

		if ( minPTS == videoPts )
			i = qMax( 0, player->clipIndex( t ) - 1 );
		else
			i = qMax( 0, player->clipIndexAudio( t ) - 1 );

		for ( ; i < t->clipCount(); ++i ) {
			c = t->clipAt( i );
			if ( (c->position() + c->length()) < minPTS - margin ) {
				player->setInput( c, NULL );
			}
			else if ( c->position() <= (maxPTS + FORWARDLOOKUP) ) {
				if ( !(in = player->input( c )) )
					in = getClipInput( c, minPTS, scene, player, false );
				prepareNestedInputs( in, depth );
			}
			else
				break;
		}
	}

	player->update = false;
}



void Sampler::prepareInputsBackward( Scene *scene, ScenePlayer *player, double videoPts, double minPTS, double maxPTS, int depth )
{
	int i, j;
	Clip *c = NULL;
	InputBase *in = NULL;
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;

	for ( j = 0; j < scene->tracks.count(); ++j ) {
		Track *t = scene->tracks.at(j);
		if ( player->update )
			player->resetIndexes( t, true );

		if ( minPTS == videoPts )
			i = qMin( t->clipCount() - 1, player->clipIndex( t ) + 1 );
		else
			i = qMin( t->clipCount() - 1, player->clipIndexAudio( t ) + 1 );

		for ( ; i >= 0; --i ) {
			c = t->clipAt( i );
			if ( c->position() > maxPTS + margin ) {
				player->setInput( c, NULL );
			}
			else if ( (c->position() + c->length()) >= (minPTS - FORWARDLOOKUP) ) {
				if ( !(in = player->input( c )) )
					in = getClipInput( c, maxPTS, scene, player, true );
				prepareNestedInputs( in, depth );
			}
			else
				break;
		}
	}

	player->update = false;
}
