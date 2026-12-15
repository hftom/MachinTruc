#ifndef INPUT_TIMELINE_H
#define INPUT_TIMELINE_H

#include "input/input.h"
#include "engine/movitchain.h"

class Scene;
class ScenePlayer;



// What makes a picture of a timeline: the composer.
class TimelineRenderer
{
public:
	virtual ~TimelineRenderer() {}
	// A picture of the timeline at pts, read by the player, to be deleted by the caller. NULL if it can't be made.
	virtual Frame* renderTimeline( Scene *scene, ScenePlayer *player, MovitChain &chain, double pts, bool backward ) = 0;
	// The sound of nSamples of the timeline from pts, read by the player.
	virtual Frame* renderTimelineAudio( Scene *scene, ScenePlayer *player, int nSamples, double pts, bool backward ) = 0;
};



// A timeline shown in another: its pictures are composed as the ones of the project, then used as the ones of a file.
// It has its own player, which reads the timeline where the clip is.
class InputTimeline : public InputBase
{
	Q_OBJECT
public:
	InputTimeline();
	~InputTimeline();

	// the timeline to show, NULL for none; the renderer being the one of the sampler
	void setTimeline( Scene *s, TimelineRenderer *r );
	Scene* timeline() const { return scene; }
	// where it reads the timeline, for the sampler to prepare the inputs of what it will read
	ScenePlayer* scenePlayer() const { return player; }
	double videoPts() const { return currentVideoPTS; }
	double audioPts() const { return currentAudioPTS; }
	bool isBackward() const { return backward; }

	bool probe( QString, Profile* ) { return false; }
	bool open( QString fn );
	void openSeekPlay( QString fn, double p, bool backward = false );
	double seekTo( double p );
	void play( bool ) {}
	Frame *getVideoFrame();
	Frame *getAudioFrame( int nSamples );

private:
	Scene *scene;
	ScenePlayer *player;
	TimelineRenderer *renderer;
	MovitChain chain;
	// the sound and the pictures are read apart, the sound going further when it is heard alone
	double currentVideoPTS, currentAudioPTS;
	bool backward;
};

#endif // INPUT_TIMELINE_H
