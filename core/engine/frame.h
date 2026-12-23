// kate: tab-indent on; indent-width 4; mixedindent off; indent-mode cstyle; remove-trailing-space on;

#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>

#include <QList>
#include <QMutex>
#include <QDebug>
#include <QStringList>
#include <QSharedPointer>
#include <QRectF>

#include "bufferpool.h"
#include "profile.h"
#include "glresource.h"
#include "afx/audiofilter.h"
#include "vfx/glfilter.h"



class ProjectSample;
class GLFilter;
class AudioFilter;



// A thread safe queue.
template <class T>
class MQueue : public QList<T>
{
public:
	MQueue() {}
	~MQueue() {}
	void enqueue( const T &t ) {
		mutex.lock();
		QList<T>::append(t);
		mutex.unlock();
	}
	T dequeue() {
		mutex.lock();
		T t = NULL;
		if ( !QList<T>::isEmpty() )
			t = QList<T>::takeFirst();
		mutex.unlock();
		return t;
	}
	bool queueEmpty() {
		mutex.lock();
		bool b = QList<T>::isEmpty();
		mutex.unlock();
		return b;
	}

private:
	QMutex mutex;
};



class Frame
{
public:
	enum DataType{ NONE, YUV420P, YUV422P, YUV444P, RGBA, RGB, GLSL, GLTEXTURE, LAST };

	Frame( MQueue<Frame*> *origin = NULL );
	~Frame();
	void setType( int t ) { pType = t; }
	int type() { return pType; }
	// Push the frame back in origin MQueue, release the texture and release tracks.
	void release();

	void setVideoFrame( DataType t, int w, int h, double sar, bool il, bool tff, double p, double d, int rot = 0, int size = 0, int bits = 8 );
	void setVideoFrame( Frame *src );
	// the size in bytes of the data of a picture, 0 if its data are not in memory
	static int videoSize( DataType t, int w, int h, int bits );
	// A picture which is the mix of two others of the same kind: a for w = 0, b for w = 1. False when they
	// cannot be mixed (not the same size or format, or no data); dst is then left as it was.
	static bool mixVideo( Frame *dst, Frame *a, Frame *b, double w );
	// A picture which is the two others, one after the other in its memory (the first is what a reader of the picture
	// sees), with the weight w of the second: the composer makes the picture between them from the motion it finds from
	// one to the other (see FlowInterpolator). Same conditions as mixVideo. The numbers are those of the pictures (their
	// "mmi", with the provider of dst), which tell the composer that it has them already.
	static bool pairVideo( Frame *dst, Frame *a, Frame *b, double w );
	bool isFlow() const { return flowB != 0; }
	// of a pair of pictures (isFlow)
	double flowWeight;
	quint32 flowA, flowB;
	// of a picture made from two of the file (mixVideo, pairVideo): the pts of the second one and its weight. What
	// follows a picture of the file, like the stabilization, has to follow the moment which this one stands for
	double blendPts, blendWeight;
	void setFBO( FBO *f );
	FBO* fbo() { return fb; }
	void setPBO( PBO *p );
	PBO* pbo() { return pb; }
	void setFence( FENCE *f );
	FENCE* fence() { return glfence; }

	void setAudioFrame( int c, int r, int bpc, int samples, double p );
	int audioSamples() { return pAudioSamples; }
	void setAudioSamples( int n ) { pAudioSamples = n; }
	bool audioReversed;

	// PTS in microsecond
	void setPts( double p ) { pPTS = p; }
	double pts() { return pPTS; }

	int orientation() { return pOrientation; }
	void setOrientation( int o ) { pOrientation = o; }

	int bitDepth;

	// memory management indicator. See input.h
	quint32 mmi;
	QString mmiProvider;
	// video or audio data
	Buffer* getBuffer() { return buffer; }
	void setSharedBuffer( Buffer *b );
	uint8_t *data() { return (buffer ? buffer->data() : NULL); }

	// The list of input Frame used to compose this output one.
	ProjectSample *sample;
	// indicate that this frame should not be pushed in playbackBuffer
	bool isDuplicate;

	// frame profile
	Profile profile;

	// composer helpers
	int glWidth, glHeight;
	double glSAR;
	int glOVD;
	QRectF glOVDRect;
	QPointF glOVDPoint;
	QList<FilterTransform> glOVDTransformList;
	bool paddingAuto, resizeAuto, sarAuto;
	// Set when the picture is paused and not rendered to a file: an effect being
	// edited may then show something else than its result.
	bool editing;

private:
	int pType;
	FBO *fb;
	PBO *pb;
	FENCE *glfence;
	int pAudioSamples;
	double pPTS;
	int pOrientation;

	Buffer *buffer;

	MQueue<Frame*> *originQueue;
};



class TransitionSample
{
public:
	TransitionSample() : frame(NULL) {}
	void clear( bool releaseFrame ) {
		videoFilters.clear();
		audioFilters.clear();
		if ( frame && releaseFrame ) {
			delete frame;
			frame = NULL;
		}
		videoTransitionFilter.clear();
		audioTransitionFilter.clear();
	}

	Frame *frame;
	QList< QSharedPointer<GLFilter> > videoFilters;
	QList< QSharedPointer<AudioFilter> > audioFilters;

	QSharedPointer<GLFilter> videoTransitionFilter;
	QSharedPointer<AudioFilter> audioTransitionFilter;
};



class FrameSample
{
public:
	FrameSample() : frame(NULL) {}
	void clear( bool releaseFrame = true ) {
		videoFilters.clear();
		audioFilters.clear();
		if ( frame && releaseFrame ) {
			delete frame;
			frame = NULL;
		}
		transitionFrame.clear( releaseFrame );
	}

	Frame *frame;
	TransitionSample transitionFrame;
	QList< QSharedPointer<GLFilter> > videoFilters;
	QList< QSharedPointer<AudioFilter> > audioFilters;
};



class ProjectSample
{
public:
	ProjectSample() : scene( NULL ) {}
	// of what the sample was composed from, only to be compared: the timeline or the preview
	const void *scene;
	// for video only
	void copyVideoSample( ProjectSample *src ) {
		clear();
		scene = src->scene;
		for ( int i = 0; i < src->frames.count(); ++i ) {
			FrameSample *sfs = src->frames.at(i);
			FrameSample *fs = new FrameSample();
			frames.append( fs );
			if ( sfs->frame ) {
				fs->frame = new Frame();
				fs->frame->setVideoFrame( sfs->frame );
				fs->frame->setType( sfs->frame->type() );
				if ( sfs->frame->getBuffer() )
					fs->frame->setSharedBuffer( sfs->frame->getBuffer() );
				fs->videoFilters = sfs->videoFilters;
				if ( sfs->transitionFrame.frame ) {
					fs->transitionFrame.frame = new Frame();
					fs->transitionFrame.frame->setVideoFrame( sfs->transitionFrame.frame );
					fs->transitionFrame.frame->setType( sfs->transitionFrame.frame->type() );
					if ( sfs->transitionFrame.frame->getBuffer() )
						fs->transitionFrame.frame->setSharedBuffer( sfs->transitionFrame.frame->getBuffer() );
					fs->transitionFrame.videoFilters = sfs->transitionFrame.videoFilters;
					fs->transitionFrame.videoTransitionFilter = sfs->transitionFrame.videoTransitionFilter;
				}
			}
		}
	}
	~ProjectSample() {
		clear();
	}
	// A timeline shown inside is a texture drawn for one picture and used for the next ones: it can not be kept for later.
	bool hasTextureFrames() const {
		foreach ( FrameSample *fs, frames ) {
			if ( (fs->frame && fs->frame->type() == Frame::GLTEXTURE) || (fs->transitionFrame.frame && fs->transitionFrame.frame->type() == Frame::GLTEXTURE) )
				return true;
		}
		return false;
	}
	void clear() {
		while ( !frames.isEmpty() ) {
			FrameSample *f = frames.takeFirst();
			f->clear();
			delete f;
		}
	}

	QList<FrameSample*> frames;
};

#endif // FRAME_H
