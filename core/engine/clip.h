#ifndef CLIP_H
#define CLIP_H

#include <QList>

#include "engine/cut.h"
#include "transition.h"

#include "vfx/glfilter.h"
#include "afx/audiofilter.h"
#include "input/input.h"
#include "engine/timemap.h"



// What of a clip the edits of its ends and of its speed change, and which undoing them must bring back as it was:
// the sides cannot give it back (a part of the speed curve which was cut off is gone).
struct ClipState
{
	ClipState() : start( 0 ), speed( 1 ), blend( false ), flow( false ) {}
	bool operator==( const ClipState &o ) const { return start == o.start && speed == o.speed && map == o.map && blend == o.blend && flow == o.flow; }
	bool operator!=( const ClipState &o ) const { return !(*this == o); }

	double start;
	double speed;
	TimeMap map;
	// the pictures of a slow clip are mixed with the next ones (see Clip::speedBlend)
	bool blend;
	// and by the optical flow between them (see Clip::speedFlow)
	bool flow;
};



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
	
	// negative: the file is played backward
	double getSpeed() { return speed; }
	void setSpeed( double s ) { speed = s; timeMap.setConstant( qAbs( s ) ); }
	// how fast the file goes by along the clip, without the direction
	const TimeMap & getTimeMap() const { return timeMap; }
	// a speed which changes along the clip; the direction stays the one of setSpeed (its sign)
	void setTimeMap( const TimeMap &map ) { timeMap = map; }
	// the length of file used by the clip from its time t0 to t1 (0 is its first picture)
	double sourceSpan( double t0, double t1 ) const { return timeMap.span( t0, t1 ); }
	// the length of file used by the clip
	double sourceLength() const { return timeMap.span( 0, clipLength ); }
	double sourceLength( double clipTime ) const { return timeMap.span( 0, clipTime ); }
	// the file moved under the clip by a move of this size along it (signed like the speed)
	double sourceShift( double move ) const;
	// the first d of the clip are taken off (d < 0: added): the speed goes on from there
	void trimHead( double d ) { timeMap.trimHead( d ); }
	// When the clip goes slower than its file, the picture shown is a mix of the two pictures of the file
	// around its moment, instead of the nearest one shown again and again.
	bool speedBlend() const { return blendFrames; }
	void setSpeedBlend( bool b ) { blendFrames = b; }
	// The mix of the two pictures is made along their motion, found by the optical flow between them, so that what
	// moves goes through the moments between them instead of fading. Only where the pictures are mixed.
	bool speedFlow() const { return flowFrames; }
	void setSpeedFlow( bool b ) { flowFrames = b; }
	ClipState state() const;
	void setState( const ClipState &s );
	// how much longer the clip is when `room` of the file is added at one end of it
	double timeForRoom( double room, bool atStart ) const;
	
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
	TimeMap timeMap;
	bool blendFrames, flowFrames;
	bool soundOff, pictureOff;
};

#endif //CLIP_H
