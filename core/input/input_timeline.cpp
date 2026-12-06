#include "input/input_timeline.h"
#include "engine/scene.h"
#include "engine/sceneplayer.h"



InputTimeline::InputTimeline()
	: InputBase(),
	scene( NULL ),
	player( NULL ),
	renderer( NULL ),
	currentVideoPTS( 0 ),
	currentAudioPTS( 0 ),
	backward( false )
{
	inputType = TIMELINE;
	haveVideo = true;
	haveAudio = true;
}



InputTimeline::~InputTimeline()
{
	delete player;
}



void InputTimeline::setTimeline( Scene *s, TimelineRenderer *r )
{
	renderer = r;
	if ( s == scene )
		return;
	delete player;
	player = NULL;
	scene = s;
	if ( scene )
		player = new ScenePlayer( scene );
}



bool InputTimeline::open( QString fn )
{
	mmiSeek();
	sourceName = fn;
	return true;
}



void InputTimeline::openSeekPlay( QString fn, double p, bool back )
{
	open( fn );
	backward = back;
	seekTo( p );
}



double InputTimeline::seekTo( double p )
{
	mmiSeek();
	currentVideoPTS = currentAudioPTS = p;
	if ( scene && player ) {
		QMutexLocker ml( &scene->mutex );
		player->releaseInputs();
		player->resetIndexes( backward );
		player->update = true;
	}
	return currentVideoPTS;
}



Frame* InputTimeline::getAudioFrame( int nSamples )
{
	if ( !scene || !player || !renderer )
		return NULL;

	double d = outProfile.getVideoFrameDuration();
	// a speed other than 1 would make another sound of it: none
	if ( speed != 1 ) {
		currentAudioPTS += backward ? -d : d;
		return NULL;
	}
	Frame *f = renderer->renderTimelineAudio( scene, player, nSamples, currentAudioPTS, backward );
	currentAudioPTS += backward ? -d : d;
	return f;
}



Frame* InputTimeline::getVideoFrame()
{
	if ( !scene || !player || !renderer )
		return NULL;

	Frame *f = renderer->renderTimeline( scene, player, chain, currentVideoPTS, backward );
	double d = outProfile.getVideoFrameDuration();
	currentVideoPTS += backward ? -d : d;
	return f;
}
