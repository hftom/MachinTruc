#include "input/input_timeline.h"
#include "engine/scene.h"
#include "engine/sceneplayer.h"



InputTimeline::InputTimeline()
	: InputBase(),
	scene( NULL ),
	player( NULL ),
	renderer( NULL ),
	currentVideoPTS( 0 ),
	backward( false )
{
	inputType = TIMELINE;
	haveVideo = true;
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
	currentVideoPTS = p;
	if ( scene && player ) {
		QMutexLocker ml( &scene->mutex );
		player->releaseInputs();
		player->resetIndexes( backward );
		player->update = true;
	}
	return currentVideoPTS;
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
