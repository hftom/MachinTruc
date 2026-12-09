#ifndef TRACK_H
#define TRACK_H

#include <QList>

#include "vfx/glfilter.h"
#include "input/input.h"
#include "engine/clip.h"



class Track
{
public:
	Track();
	~Track();

	bool insertClip( Clip *c );
	bool insertClipAt( Clip *c, int idx );
	int indexOf( Clip *c );
	Clip* removeClip( int idx );
	bool removeClip( Clip *c );
	int clipCount();
	Clip* clipAt( int i );

	// The sound or the picture of all the clips of the track left out of the mix.
	bool audioMuted() const { return soundOff; }
	void setAudioMuted( bool b ) { soundOff = b; }
	bool videoMuted() const { return pictureOff; }
	void setVideoMuted( bool b ) { pictureOff = b; }

private:
	QList<Clip*> clips;
	bool soundOff = false, pictureOff = false;
};
#endif //TRACK_H
