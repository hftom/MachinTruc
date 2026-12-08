#include "util.h"

#include "filtercollection.h"
#include "transition.h"



Transition::Transition( double posInTrackPTS, double len )
	: posInTrack( posInTrackPTS ),
	transitionLength( len ),
	frameDuration( 40000 )
{
	videoFilter = FilterCollection::getGlobalInstance()->videoTransitions.first().create().staticCast<GLFilter>();
	videoFilter->setPosition( posInTrack );
	videoFilter->setLength( transitionLength );
	
	audioFilter = FilterCollection::getGlobalInstance()->audioTransitions.first().create().staticCast<AudioFilter>();
	audioFilter->setPosition( posInTrack );
	audioFilter->setLength( transitionLength );
}



Transition::Transition(Transition *trans)
{
	videoFilter = trans->getVideoFilter();
	audioFilter = trans->getAudioFilter();
	setLength(trans->length());
	setPosition(trans->position());
	setFrameDuration(trans->getFrameDuration());
}



Transition* Transition::clone()
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	Transition *t = new Transition( posInTrack, transitionLength );
	t->setFrameDuration( frameDuration );
	QSharedPointer<Filter> vf = fc->createVideoTransitionFilter( videoFilter->getIdentifier() );
	if ( !vf.isNull() ) {
		videoFilter->duplicateFilter( vf );
		t->setVideoFilter( vf.staticCast<GLFilter>() );
	}
	QSharedPointer<Filter> af = fc->createAudioTransitionFilter( audioFilter->getIdentifier() );
	if ( !af.isNull() ) {
		audioFilter->duplicateFilter( af );
		t->setAudioFilter( af.staticCast<AudioFilter>() );
	}
	return t;
}



void Transition::setVideoFilter( QSharedPointer<GLFilter> f )
{
	videoFilter = f;
	videoFilter->setPosition( posInTrack );
	videoFilter->setLength( transitionLength );
}



void Transition::setAudioFilter( QSharedPointer<AudioFilter> f )
{
	audioFilter = f;
	audioFilter->setPosition( posInTrack );
	audioFilter->setLength( transitionLength );
}



void Transition::setPosition( double p )
{
	posInTrack = p;
	videoFilter->setPosition( posInTrack );
	audioFilter->setPosition( posInTrack );
}



double Transition::length()
{
	return nearestPTS( transitionLength, frameDuration );
}



void Transition::setLength( double len )
{
	transitionLength = len;
	videoFilter->setLength( transitionLength );
	audioFilter->setLength( transitionLength );
}
