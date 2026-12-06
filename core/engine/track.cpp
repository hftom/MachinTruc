#include <QList>

#include "engine/track.h"



Track::Track()
{
}



Track::~Track()
{
}



bool Track::insertClip( Clip *c )
{
	clips.append( c );
	return true;
}



bool Track::insertClipAt( Clip *c, int idx )
{
	clips.insert( idx, c );
	return true;
}



int Track::indexOf( Clip *c )
{
	return clips.indexOf( c );
}



Clip* Track::removeClip( int idx ) 
{
	return clips.takeAt( idx );
}



bool Track::removeClip( Clip *c )
{
	return clips.removeOne( c );
}



int Track::clipCount()
{
	return clips.count();
}



Clip* Track::clipAt( int i )
{
	return clips.at( i );
}
