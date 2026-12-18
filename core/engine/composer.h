#ifndef COMPOSER_H
#define COMPOSER_H

#include <movit/util.h>
#include "movitchain.h"
#include "vfx/movitbackground.h"
#include "vfx/glchecker.h"
#include "filtercollection.h"
#include "afx/audiolimiter.h"
#include "afx/audioducker.h"

#include "engine/glworkcontext.h"
#include <atomic>

#include <QThread>

#include "engine/sampler.h"
#include "input/input_timeline.h"



using namespace movit;



class ItcMsg
{
public:
	enum MsgType{ RENDERSTOP, RENDERPLAY, RENDERSETPLAYBACKBUFFER, RENDERFRAMEBYFRAME, RENDERFRAMEBYFRAMESETPLAYBACKBUFFER, RENDERSKIPBY, RENDERSEEK, RENDERUPDATE };
	ItcMsg()
		: msgType( RENDERSTOP ) {}
	ItcMsg( int type )
		: msgType( type ) {}
	ItcMsg( double p, bool b, bool s, bool snd )
		: msgType( RENDERSEEK ), pts( p ), backward( b ), seek( s ), sound( snd ) {}
	ItcMsg( bool bw )
		: msgType( RENDERSETPLAYBACKBUFFER ), backward( bw ) {}
	ItcMsg( int type, int s )
		: msgType( type ), step( s ) {}
	ItcMsg( int type, bool bw )
		: msgType( type ), backward( bw ) {}

	int msgType;
	double pts;
	bool backward, seek;
	// of a RENDERSEEK: the user moved the playhead, to be heard
	bool sound;
	int step;
};


#ifndef Q_OS_UNIX
class MyShaderReader : public movit::ShaderReader
{
public:
	virtual std::string readFile(const std::string &filename);
};
#endif



class Composer : public QThread, public TimelineRenderer
{
	Q_OBJECT
public:
	Composer( Sampler *samp, PlaybackBuffer *pb );
	~Composer();

	void play( bool b, bool backward = false );
	void setPlaybackBuffer( bool backward );
	void seekTo( double p, bool backward = false, bool seek = true, bool sound = false );
	void frameByFrame();
	void frameByFrameSetPlaybackBuffer( bool backward );
	void skipBy( int step );
	void updateFrame();
	bool isPlaying();

	void setOutputResize( QSize size ) { outputResize = size; }

	// for the clips showing a timeline: called from this thread
	Frame* renderTimeline( Scene *scene, ScenePlayer *player, MovitChain &chain, double pts, bool backward );
	Frame* renderTimelineAudio( Scene *scene, ScenePlayer *player, int nSamples, double pts, bool backward );

public slots:
	bool setSharedContext( GLWorkContext *shared );
	void discardFrame( int );

private:
	void run();
	// more: the sound may go further than the frame shown
	void runOneShot( Frame *f, bool sound = false, bool more = true );
	void composeMoreSound();

	int process( Frame **frame );
	Frame* getNextFrame( Frame *dst, int &track );
	void waitFence();
	bool renderVideoFrame( Frame *dst );
	// where a picture is composed: the project, or a timeline shown inside another
	struct RenderContext {
		MovitChain *chain;
		Profile profile;
		double pts;
		bool nested;
	};
	RenderContext mainContext() {
		RenderContext rc;
		rc.chain = &movitChain;
		rc.profile = sampler->getProfile();
		rc.pts = sampler->currentPTS();
		rc.nested = false;
		return rc;
	}
	void movitFrameDescriptor( QString prefix, Frame *f, QList< QSharedPointer<GLFilter> > *filters, QStringList &desc, Profile *projectProfile, const RenderContext &rc );
	Effect* movitFrameBuild( Frame *f, QList< QSharedPointer<GLFilter> > *filters, MovitBranch **newBranch, MovitChain &movitChain );
	void movitRender( Frame *dst, bool update, const RenderContext &rc );
	bool getNextAudioFrame( Frame *dst, int &track );
	Buffer* processAudioFrame( FrameSample *sample, int nsamples, int bitsPerSample, Profile *profile );
	template <class T> void duckTracks( QList<T> &tracks, int nSamples, Profile *profile, double pts );
	// where a sound is mixed: the project, or a timeline shown inside another
	struct AudioContext {
		Scene *scene;
		ScenePlayer *player;
		Profile profile;
		double pts;
		bool backward, nested;
	};
	bool renderAudioFrame( Frame *dst, int nSamples );
	bool renderAudioFrame( Frame *dst, int nSamples, const AudioContext &ac );

	bool playBackward;
	bool running, playing;
	// a stop has been asked and not yet taken into account
	bool stopQueued;
	bool oneShot;
	// the frame composed alone is to be heard
	bool oneShotSound;
	QByteArray oneShotAudio;
	// the inputs gave sound beyond the frame shown: to be sought again before going on
	bool soundAhead;
	// Pictures to drop, to catch up when the display is late. Written by the thread of the interface (the late pictures are told there)
	// and by the one of the composer.
	std::atomic<int> skipFrame;
	// Whether the late display is to be caught up: only for the playback shown, not for a step, a seek or an export, which want every picture.
	bool skipAllowed() const;
	// the samples of the sound which go with the next picture
	int nextAudioSamples( const Profile &projectProfile );
	// the sound which is still to be composed when the pictures have reached the end of the scene
	void finishAudio();
	// the message the thread of the composer is handling (its own copy, in run()), told to the other threads
	std::atomic<int> msgNow;
	QList<ItcMsg> itcMsgList;
	QMutex itcMutex;

	GLuint mask_texture;

	GLWorkContext *hiddenContext;
	GLResource gl;
	FENCE *composerFence;
	
	GLOverlay overlayFilter;
	GLOrientation orientationFilter;
	GLResize resizeFilter;
	GLPadding paddingFilter;

	MovitBackground movitBackground;
	// instead of it, to see what is transparent
	GLChecker checkerBackground;
	MovitChain movitChain;
	AudioLimiter limiter;
	ResourcePool *movitPool;

	Sampler *sampler;
	PlaybackBuffer *playbackBuffer;
	double audioSampleDelta;

	QSize outputResize;

signals:
	void newFrame( Frame* );
	void paused( bool );
	void flushMetronom();

};

#endif // COMPOSER_H
