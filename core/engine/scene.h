#ifndef SCENE_H
#define SCENE_H

#define FORWARDLOOKUP 2 * MICROSECOND // µs

#include <QMutex>
#include <QSet>

#include "engine/clip.h"
#include "engine/track.h"
#include "engine/sceneplayer.h"



class Scene
{
public:
	Scene( Profile p );
	~Scene();
	
	// what the tabs show; empty if it has none
	QString name() const { return sceneName; }
	void setName( const QString &n ) { sceneName = n; }
	// what tells it from the others, kept in the project file: the clips showing it name it so
	QString id() const { return sceneId; }
	void setId( const QString &i ) { sceneId = i; }
	// The source to make a clip of it in another timeline, made when needed and deleted with the scene. Its
	// duration and name are those of the timeline now.
	Source* source();
	// brings the source up to date, if one was made
	void refreshSource() { if ( asSource ) source(); }
	bool setProfile( Profile &p );
	// What a change of the frame rate does to the keys of the animations (nothing is changed): the keys moved to another frame
	// and the ones merged with another key.
	void animationKeysToAlign( const Profile &p, int &moved, int &merged );
	Profile & getProfile() { return profile; }
	
	void drain();
	bool removeTrack( int index );
	bool addTrack( int index );
	
	Clip* createClip( Source *src, double posInTrackPTS, double strt, double len );
	Clip* duplicateClip(Clip *c);
	// what undoing an edit of a clip gives back to it
	void setClipState( Clip *clip, const ClipState &state );
	
	bool effectCanMove( Clip *clip, double &newPos, bool isVideo, int index );
	void effectMove( Clip *clip, double newPos, bool isVideo, int index );
	bool effectCanResizeStart( Clip *clip, double &newPos, double endPos, bool isVideo, int index );
	void effectResizeStart( Clip *clip, double newPos, double newLength, bool isVideo, int index );
	bool effectCanResize( Clip *clip, double &newLength, bool isVideo, int index );
	void effectResize( Clip *clip, double newLength, bool isVideo, int index );
	
	bool canResizeStart( Clip *clip, double &newPos, double endPos, int track );
	void resizeStart( Clip *clip, double newPos, double newLength, int track );
	bool canResize( Clip *clip, double &newLength, int track );
	void resize( Clip *clip, double newLength, int track );
	bool canMove( Clip *clip, double clipLength, double &newPos, int newTrack );
	void move( Clip *clip, int clipTrack, double newPos, int newTrack );
	bool canMoveMulti( Clip *clip, double clipLength, double &newPos, int track );
	void moveMulti( Clip *clip, int clipTrack, double newPos );
	// the first clip of each track starting at pts or after, NULL if none
	QList<Clip*> firstClipsFrom( double pts );
	// Whether everything starting where this clip starts, or after, on all tracks, can move with it. newPos is limited
	// so that no clip of another track is moved over the one before it. The move is done with moveMulti on each track.
	bool canMoveAllTracks( Clip *clip, int track, double &newPos );
	void addClip( Clip *clip, int track );
	bool removeClip( Clip *clip );
	Transition* getTailTransition(Clip *clip, int track);
	Clip* getTailClip(Clip *clip, int track);
	bool canSplitClip(Clip *clip, int track, double pts);
	Clip* sceneSplitClip( Clip *clip, int track, double pts );
	
	double nextEdge(double pts);
	double previousEdge(double pts);
	
	double getDuration();

	// The marked zone, the part to export. Each bound can be set alone, -1 if
	// not set. The end is the one of the last frame of the zone.
	void setZoneIn( double pts );
	void setZoneOut( double end );
	void clearZone() { zoneIn = zoneOut = -1; }
	double getZoneIn() const { return zoneIn; }
	double getZoneOut() const { return zoneOut; }
	// the zone within the timeline; false if there is none
	bool getZone( double &start, double &end );

	// Ripple editing: what comes after a clip follows when it is deleted or
	// trimmed. Followers are the clips after it on its track and, with
	// allTracks, the clips of the other tracks starting at its end or later,
	// except one joined by a transition to a clip which stays.
	QList<Clip*> rippleFollowers( Clip *clip, int track, bool allTracks, QList<int> &ltracks );
	// a move of the followers to the left is limited so that none of another track covers the clip before it
	double rippleLimit( const QList<Clip*> &followers, const QList<int> &ltracks, int track, double delta );
	// the move of the followers when the clip is removed: gaps and transitions of the others stay
	double rippleDeleteDelta( Clip *clip, int track );
	void shiftClips( const QList<Clip*> &clips, double delta );
	// whether the length can be changed at one end, newLength being limited to what is possible
	bool canTrim( Clip *clip, int track, bool atStart, double &newLength, bool allTracks );
	// changes the length at one end, the clip staying where it starts
	void trimClip( Clip *clip, bool atStart, double newLength );

	// Rolling edit: the cut between a clip and the next one, touching or joined
	// by a transition, moves; what is around stays. NULL if there is none.
	Clip* rollPartner( Clip *clip, int track, bool atStart );
	double rollLimit( Clip *left, Clip *right, int track, double delta );
	void roll( Clip *left, Clip *right, double delta );
	// Slip: the clip stays, showing another part of its file. delta is how far
	// the pictures are dragged: to the right, earlier ones come in.
	double slipStart( Clip *clip, double delta );
	void slip( Clip *clip, double newStart );

	// The players reading this scene, told of what is edited. They are the ones of the sampler.
	void addPlayer( ScenePlayer *p ) { QMutexLocker ml( &mutex ); players.append( p ); }
	void removePlayer( ScenePlayer *p ) { QMutexLocker ml( &mutex ); players.removeOne( p ); }
	// what is read has changed, wherever it is read, or only near the given positions
	void changed();
	void changed( double begin, double end );
	// the input read for the clip is not to be kept
	void forgetInput( Clip *clip );
	// whether a clip of this timeline shows the other one, or one showing it: it would show itself
	bool shows( Scene *other );

	QList<Track*> tracks;
	// recursive: the edits which call each other (the profile moves clips) take it each time
	QRecursiveMutex mutex;
	// The timelines which have had a clip of this one: the history of their edits holds clips of its source, which
	// the deletion of this timeline frees. Pointers to compare only, they can be gone.
	QSet<Scene*> shownIn;
	
	// at an end of a clip: what the file holds, and the transitions need
	double maxLength( Clip *clip, bool atStart );

private:
	double minLength( Clip *clip, int track );
	bool checkPlacement( Clip *clip, int track, double clipPos, double clipLength );
	void removeTransitions( Clip *clip, int oldTrack, int newTrack, int newIndex, double clipPos, double clipLength, double margin, bool multi = false );
	void updateTransitions( Clip *clip, int newTrack, double margin );
	bool clipLessThan( double margin, double cpos, double clen, double pos );	
	bool collidesWith( double margin, double cpos, double pos, double len );
	
	QList<double> zoneStops();
	
	QList<ScenePlayer*> players;
	Profile profile;
	QString sceneName, sceneId;
	Source *asSource;
	double zoneIn, zoneOut;
};

#endif //SCENE_H
