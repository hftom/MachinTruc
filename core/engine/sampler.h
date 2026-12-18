#ifndef SAMPLER_H
#define SAMPLER_H

#include <QTimer>

#include "input/input_ff.h"
#include "input/input_image.h"
#include "input/input_glsl.h"
#include "input/input_timeline.h"

#include "engine/scene.h"
#include "afx/audioanalyzedfilter.h"
#include "engine/metronom.h"



class Composer;



// a sound under what the preview shows, with its effects
struct PreviewSound
{
	Source *source;
	QList< QSharedPointer<AudioFilter> > filters;
};



class Sampler : public QObject
{
	Q_OBJECT
public:
	Sampler();
	~Sampler();

	void getVideoTracks( Frame *dst );
	// What is to be composed at the position of a player, of any scene: for a timeline shown inside another.
	// Only the one shown is buffered.
	void getVideoTracks( Frame *dst, Scene *scene, ScenePlayer *player, bool playBackward, bool buffered );
	void getAudioTracks( Frame *dst, int nSamples );
	// the sound of a scene at the position of a player: for a timeline inside another
	void getAudioTracks( Frame *dst, int nSamples, Scene *scene, ScenePlayer *player, bool playBackward, bool buffered );
	// starts the missing analyses of the files, returns how many clips still wait for one
	int requestAudioAnalyses();
	void prepareInputs();
	bool sceneEndReached();
	double currentSceneDuration();
	double currentTimelineSceneDuration();
	double currentPTS();
	double currentPTSAudio();
	void shiftCurrentPTS();
	void shiftCurrentPTSAudio();
	void rewardPTS();
	
	void setOutputResize( QSize size );
	
	void newProject( Profile p );
	// changes the properties of a source, whose frames are then read again
	void setSourceOverrides( Source *source, int forced, const Profile &values );
	bool setProfile( Profile p );
	void animationKeysToAlign( Profile p, int &moved, int &merged );
	Profile getProfile();
	Metronom* getMetronom() { return metronom; }
	bool isPlayingBackward() const { return playBackward; }
	bool play( bool b, bool backward = false );
	
	bool trackRequest( bool rm, int index );
	void clearAll();
	bool isProjectEmpty();
	QList<Scene*> getSceneList() { return sceneList; }
	Scene* getCurrentScene() { return timelineScene; }
	// of the source shown by the preview, which may differ from the timeline one
	// where the timeline will show when it comes back, while the preview is on screen
	void setTimelinePTS( double pts ) { setScenePTS( timelineScene, pts ); }
	// where the timeline shown is read: its playhead, the picture after the one shown while playing
	double timelinePTS() { return scenePTS( timelineScene ); }
	// where a scene is read, the position of its pictures and of its sound
	double scenePTS( Scene *scene );
	void setScenePTS( Scene *scene, double pts );
	double previewFrameDuration() { return preview->getProfile().getVideoFrameDuration(); }
	void setSceneList( QList<Scene*> list );
	// The timelines of the project: one is shown, and edited, at a time. Each keeps its own
	// position. The others are not read, nor do they hold inputs.
	int timelineIndex() { return sceneList.indexOf( timelineScene ); }
	// Shows another one, at the position it had. The one left is given the position where it stays.
	bool selectTimeline( int index, double leavingPts );
	// A new timeline after the others, empty with the tracks of a new project, or a copy of one
	// (the index of the timeline to copy). Not shown.
	Scene* addTimeline( int copyOf = -1 );
	// Not the last one. If it is the one shown, the one before is shown at its position.
	bool removeTimeline( int index );
	// the timelines having a clip which shows this one
	QList<Scene*> timelinesShowing( Scene *scene );
	bool previewMode() { return currentScene == preview; }
	// a demonstration is shown on a checkerboard; read by the composer thread
	bool checkerShown() { return demoShown && previewMode(); }
	// added to the time of the patterns of the preview
	double previewPatternTime() { return previewMode() ? patternTime : 0; }
	
	// called from composer thread
	void fromComposerSeekTo( double p, bool backward = false, bool seek = true );
	double fromComposerSetPlaybackBuffer( bool backward );
	bool fromComposerUpdateFrame( Frame *f );
	// a picture made from another timeline than the one read: it is not to be drawn again
	bool fromComposerIsOtherScene( Frame *f ) { return f->sample && f->sample->scene && f->sample->scene != currentScene; }
	void fromComposerReleaseVideoFrame( Frame *f );

public slots:
	bool setComposerContext( GLWorkContext *shared );
	void setMetronomContext( GLWorkContext *shared );
	void switchMode( bool down );
	void setSource( Source *source, double pts );
	// The preview of a source with these effects on it, from its start. Other
	// tracks can be heard under it; length 0 for the one of the source. Start is
	// the time a pattern has reached when it begins: the pictures it draws
	// depend on it.
	void setDemo( Source *source, const QList< QSharedPointer<GLFilter> > &filters,
		const QList<PreviewSound> &sounds = QList<PreviewSound>(), double length = 0, double start = 0 );
	// The preview of a transition: the picture of a, then b, joined by the picture transition of this
	// identifier, which takes the middle of the length.
	void setTransitionDemo( Source *a, Source *b, const QString &identifier, double length, double overlap );
	void wheelSeek( int a );
	// sound: to be heard, unless this is no move of the user
	void slideSeek( double p, bool sound = true );
	void updateFrame();

	void resumeAfterSlide();

private:
	void flushQueuedFrames();
	// replaces what the preview shows, without seeking; start: see setDemo
	void loadPreview( Source *source, double length = 0, double start = 0 );
	void requestSeek( double p, bool backward = false, bool sound = false );
	void seekAfterShownFrame( bool sound = false );
	void drainScenes();
	void stopComposer();
	Clip* searchCurrentClip( int &i, Track *t, int clipIndex, double pts, double margin );
	Clip* searchCurrentClip( int &i, Track *t, int clipIndex, double pts, double margin, bool playBackward );
	// the inputs of the clips a player will read soon, in the scene it reads and in the timelines shown by those clips
	void prepareInputs( Scene *scene, ScenePlayer *player, double videoPts, double minPTS, double maxPTS, bool backward, int depth );
	void prepareInputsBackward( Scene *scene, ScenePlayer *player, double videoPts, double minPTS, double maxPTS, int depth );
	void prepareNestedInputs( InputBase *in, int depth );
	int updateVideoFrame( Frame *dst );
	void updateAudioFrame( Frame *dst );
	InputBase* getInput( QString fn, InputBase::InputType type );
	InputBase* getClipInput( Clip *c, double pts );
	InputBase* getClipInput( Clip *c, double pts, Scene *scene, ScenePlayer *player, bool playBackward );

	ScenePlayer* playerOf( Scene *scene );
	void deletePlayer( Scene *scene );
	void setCurrentScene( Scene *scene );

	QList<Scene*> sceneList;
	Scene *timelineScene;
	Scene *preview;
	Scene *currentScene;
	// where the scenes are read: one for each, made when needed
	QHash<Scene*, ScenePlayer*> players;
	// the one of the scene being read
	ScenePlayer *reading;
	QList<InputBase*> inputs;

	bool playBackward;
	// the preview holds a demonstration
	bool demoShown;
	double patternTime;
	PlaybackBuffer playbackBuffer;
	double bufferedPlaybackPts;
	// the position of the composer is not the one following the shown frame
	bool composerAhead;
	// a seek of the user is being done, and the last position asked while it was
	bool sliding, slideAsked, slideSound;
	double slidePts;
	// the playback stopped by a move of the playhead goes on when the moves stop
	bool slideResume;
	QTimer slideResumeTimer;
	
	Metronom *metronom;
	Composer *composer;

signals:
	void modeSwitched();
	void paused( bool );
	void newFrame( Frame* );
};

#endif // SAMPLER_H
