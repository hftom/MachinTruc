#include "engine/sceneplayer.h"
#include "engine/scene.h"



ScenePlayer::ScenePlayer( Scene *s )
	: pts( 0 ),
	ptsAudio( 0 ),
	update( true ),
	pScene( s )
{
	s->addPlayer( this );
}



ScenePlayer::~ScenePlayer()
{
	releaseInputs();
	if ( pScene )
		pScene->removePlayer( this );
}



void ScenePlayer::resetIndexes( Track *t, bool backward )
{
	Index &i = indexes[t];
	i.video = i.audio = backward ? t->clipCount() - 1 : 0;
}



void ScenePlayer::resetIndexes( bool backward )
{
	foreach ( Track *t, pScene->tracks )
		resetIndexes( t, backward );
}



void ScenePlayer::setInput( Clip *c, InputBase *in )
{
	InputBase *old = inputs.value( c );
	if ( old && old != in )
		old->setUsed( false );
	if ( in ) {
		inputs.insert( c, in );
		in->setUsed( true );
	}
	else
		inputs.remove( c );
}



void ScenePlayer::releaseInputs()
{
	foreach ( InputBase *in, inputs )
		in->setUsed( false );
	inputs.clear();
}
