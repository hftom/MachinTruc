#include "engine/scene.h"
#include "engine/util.h"

#include "testtimeline.h"



namespace {

const double SECOND = 1000000;

// three tracks at 25 images per second, times in seconds:
// 0: [0,2] [5,7]     1: [1,9]     2: [3,4] [6,8]
class Timeline3
{
public:
	Timeline3() {
		Profile p;
		p.setVideoFrameRate( 25 );
		p.setVideoFrameDuration( SECOND / 25 );
		p.setStreamDuration( 100 * SECOND );
		source = new Source( InputBase::GLSL, "blank", p );
		scene = new Scene( p );
		while ( scene->tracks.count() < 3 )
			scene->tracks.append( new Track() );
		a = add( 0, 0, 2 );
		b = add( 0, 5, 2 );
		longClip = add( 1, 1, 8 );
		c = add( 2, 3, 1 );
		d = add( 2, 6, 2 );
	}
	~Timeline3() {
		delete scene;
		source->release();
	}

	void moveAll( Clip *clip, double newPos ) {
		double delta = newPos - clip->position();
		QList<Clip*> firsts = scene->firstClipsFrom( clip->position() );
		for ( int t = 0; t < firsts.count(); ++t ) {
			if ( firsts[t] )
				scene->moveMulti( firsts[t], t, firsts[t]->position() + delta );
		}
	}

	Scene *scene;
	Source *source;
	Clip *a, *b, *longClip, *c, *d;

private:
	Clip* add( int track, double position, double length ) {
		Clip *clip = scene->createClip( source, position * SECOND, 0, length * SECOND );
		scene->addClip( clip, track );
		return clip;
	}
};

}



void TestTimeline::firstClipsOfEachTrack()
{
	Timeline3 t;
	QList<Clip*> firsts = t.scene->firstClipsFrom( 5 * SECOND );
	QCOMPARE( firsts[0], t.b );
	QCOMPARE( firsts[1], (Clip*)NULL );  // started before
	QCOMPARE( firsts[2], t.d );
}



void TestTimeline::allTracksMoveToTheRight()
{
	Timeline3 t;
	double pos = 8 * SECOND;
	QVERIFY( t.scene->canMoveAllTracks( t.b, 0, pos ) );
	QCOMPARE( pos, 8 * SECOND );
	t.moveAll( t.b, pos );
	QCOMPARE( t.a->position(), 0.0 );
	QCOMPARE( t.b->position(), 8 * SECOND );
	QCOMPARE( t.longClip->position(), 1 * SECOND );
	QCOMPARE( t.c->position(), 3 * SECOND );
	QCOMPARE( t.d->position(), 9 * SECOND );
}



void TestTimeline::allTracksStopOnTheClipBefore()
{
	Timeline3 t;
	// b could go back to 2 s, but d only has 2 s before it reaches c
	double pos = 2 * SECOND;
	QVERIFY( t.scene->canMoveAllTracks( t.b, 0, pos ) );
	QCOMPARE( pos, 3 * SECOND );
	t.moveAll( t.b, pos );
	QCOMPARE( t.b->position(), 3 * SECOND );
	QCOMPARE( t.d->position(), 4 * SECOND );
	QCOMPARE( t.c->position(), 3 * SECOND );
	// and no transition has been made
	QVERIFY( !t.d->getTransition() );
}
