#ifndef SCENEPLAYER_H
#define SCENEPLAYER_H

#include <QHash>

class Scene;
class Track;
class Clip;
class InputBase;



// Where a scene is read: the position of the pictures and of the sound, the clip of
// each track being read, and the input each clip is read from. The scene holds what is
// edited and saved, and several players can read the same one, each at its own place.
// The scene tells its players what is edited. A player is deleted before its scene.
class ScenePlayer
{
public:
	explicit ScenePlayer( Scene *s );
	~ScenePlayer();
	Scene* scene() const { return pScene; }

	// in microseconds
	double pts, ptsAudio;
	// edits were made: the clips to read are to be looked for again
	bool update;

	int clipIndex( Track *t ) const { return indexes.value( t ).video; }
	void setClipIndex( Track *t, int i ) { indexes[t].video = i; }
	int clipIndexAudio( Track *t ) const { return indexes.value( t ).audio; }
	void setClipIndexAudio( Track *t, int i ) { indexes[t].audio = i; }
	// the first clip of the track, or its last one going backward
	void resetIndexes( Track *t, bool backward = false );
	// of all the tracks
	void resetIndexes( bool backward = false );

	InputBase* input( Clip *c ) const { return inputs.value( c ); }
	// NULL to release the input
	void setInput( Clip *c, InputBase *in );
	void releaseInputs();

private:
	friend class Scene;
	struct Index { Index() : video( 0 ), audio( 0 ) {} int video, audio; };

	Scene *pScene;
	QHash<Track*, Index> indexes;
	QHash<Clip*, InputBase*> inputs;
};

#endif // SCENEPLAYER_H
