#ifndef CLIP_H
#define CLIP_H

#include <QList>

#include "engine/cut.h"
#include "transition.h"

#include "vfx/glfilter.h"
#include "afx/audiofilter.h"
#include "input/input.h"



class Clip
{
public:
	Clip( Source *src, double posInTrackPTS, double strt, double len );
	~Clip();

	FList< QSharedPointer<GLFilter> > videoFilters;
	FList< QSharedPointer<AudioFilter> > audioFilters;

	QString sourcePath() { return source->getFileName(); }
	const Profile & getProfile() const { return source->getProfile(); }
	
	double position() { return posInTrack; }
	void setPosition( double p );
	double start() { return clipStart; }
	void setStart( double st ) { clipStart = st; }
	double length();
	void setLength( double len );
	
	double getSpeed() { return speed; }
	void setSpeed( double s ) { speed = s; }
	
	InputBase::InputType getType() { return source->getType(); }
	
	Source * getSource() { return source; }
	Transition * getTransition() { return transition; }
	void removeTransition();
	void setTransition( double len );
	void setTransition( Transition *trans );
	
	void setFrameDuration( double d );

	// The sound or the picture left out of the mix, the clip staying where it is with its effects.
	bool audioMuted() const { return soundOff; }
	void setAudioMuted( bool b ) { soundOff = b; }
	bool videoMuted() const { return pictureOff; }
	void setVideoMuted( bool b ) { pictureOff = b; }

private:
	void newLength( Filter *f );
	
	Source *source;
	double posInTrack;
	double clipStart;
	double clipLength;
	double frameDuration;
	Transition *transition;
	
	double speed;
	bool soundOff, pictureOff;
};

#endif //CLIP_H
