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
	Timeline3( InputBase::InputType type = InputBase::GLSL ) {
		Profile p;
		p.setVideoFrameRate( 25 );
		p.setVideoFrameDuration( SECOND / 25 );
		p.setStreamDuration( 100 * SECOND );
		source = new Source( type, "blank", p );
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



namespace {

void rippleDelete( Timeline3 &t, Clip *clip, int track, bool allTracks )
{
	QList<int> ltracks;
	QList<Clip*> followers = t.scene->rippleFollowers( clip, track, allTracks, ltracks );
	double delta = t.scene->rippleLimit( followers, ltracks, track, t.scene->rippleDeleteDelta( clip, track ) );
	t.scene->removeClip( clip );
	t.scene->shiftClips( followers, delta );
	delete clip;
}

bool trim( Timeline3 &t, Clip *clip, int track, bool atStart, double length, bool allTracks )
{
	if ( !t.scene->canTrim( clip, track, atStart, length, allTracks ) )
		return false;
	QList<int> ltracks;
	QList<Clip*> followers = t.scene->rippleFollowers( clip, track, allTracks, ltracks );
	double delta = length - clip->length();
	t.scene->trimClip( clip, atStart, length );
	t.scene->shiftClips( followers, delta );
	return true;
}

}



void TestTimeline::rippleDeleteClosesTheGap()
{
	// the gap which was between the two clips stays
	Timeline3 one;
	rippleDelete( one, one.a, 0, false );
	QCOMPARE( one.b->position(), 3 * SECOND );
	QCOMPARE( one.d->position(), 6 * SECOND );

	// on all tracks: what starts after the clip follows, and no clip is covered
	Timeline3 all;
	rippleDelete( all, all.a, 0, true );
	QCOMPARE( all.b->position(), 3 * SECOND );
	QCOMPARE( all.c->position(), 1 * SECOND );
	QCOMPARE( all.d->position(), 4 * SECOND );
	QCOMPARE( all.longClip->position(), 1 * SECOND );
}



void TestTimeline::rippleDeleteKeepsTransitions()
{
	Timeline3 t;
	// b over the end of a, by half a second, and e over the end of b
	t.scene->move( t.b, 0, 1.52 * SECOND, 0 );
	Clip *e = t.scene->createClip( t.source, 3 * SECOND, 0, 2 * SECOND );
	t.scene->addClip( e, 0 );
	QVERIFY( t.b->getTransition() && e->getTransition() );
	// neither a new transition nor a gap
	rippleDelete( t, t.b, 0, false );
	QCOMPARE( e->position(), 2 * SECOND );
	QVERIFY( !e->getTransition() );
}



void TestTimeline::rippleTrim()
{
	Timeline3 t( InputBase::FFMPEG );
	t.a->setStart( 10 * SECOND );
	// shorter at the end: what follows comes closer
	QVERIFY( trim( t, t.a, 0, false, 1 * SECOND, false ) );
	QCOMPARE( t.a->length(), 1 * SECOND );
	QCOMPARE( t.b->position(), 4 * SECOND );
	QCOMPARE( t.d->position(), 6 * SECOND );
	// longer at the start: the clip stays where it is, earlier frames of the file come in
	QVERIFY( trim( t, t.a, 0, true, 4 * SECOND, false ) );
	QCOMPARE( t.a->position(), 0.0 );
	QCOMPARE( t.a->start(), 7 * SECOND );
	QCOMPARE( t.b->position(), 7 * SECOND );
}



void TestTimeline::rippleTrimLimits()
{
	Timeline3 t( InputBase::FFMPEG );
	// nothing before the beginning of the file
	double length = 10 * SECOND;
	QVERIFY( t.scene->canTrim( t.a, 0, true, length, false ) );
	QCOMPARE( length, 2 * SECOND );
	// at least one frame
	length = -5 * SECOND;
	QVERIFY( t.scene->canTrim( t.a, 0, false, length, false ) );
	QCOMPARE( length, SECOND / 25 );
	// all tracks: d has only 2 s before reaching c
	QVERIFY( trim( t, t.longClip, 1, false, 2 * SECOND, false ) );
	length = 0.04 * SECOND;
	t.b->setLength( 4 * SECOND );
	t.a->setLength( 5 * SECOND );
	t.scene->shiftClips( QList<Clip*>() << t.b << t.d, 10 * SECOND );
	QVERIFY( t.scene->canTrim( t.a, 0, false, length, true ) );
	// b would come back 4.96 s, but d is 12 s after c
	QCOMPARE( length, 0.04 * SECOND );
	t.scene->shiftClips( QList<Clip*>() << t.d, -11 * SECOND );
	length = 0.04 * SECOND;
	QVERIFY( t.scene->canTrim( t.a, 0, false, length, true ) );
	QCOMPARE( length, 4 * SECOND );
}



void TestTimeline::rollMovesTheCut()
{
	Timeline3 t( InputBase::FFMPEG );
	// a [0,2] b [5,7] do not touch
	QCOMPARE( t.scene->rollPartner( t.a, 0, false ), (Clip*)NULL );
	t.scene->move( t.b, 0, 2 * SECOND, 0 );
	t.a->setStart( 10 * SECOND );
	t.b->setStart( 20 * SECOND );
	QCOMPARE( t.scene->rollPartner( t.a, 0, false ), t.b );
	QCOMPARE( t.scene->rollPartner( t.b, 0, true ), t.a );

	t.scene->roll( t.a, t.b, t.scene->rollLimit( t.a, t.b, 0, 0.52 * SECOND ) );
	QCOMPARE( t.a->length(), 2.52 * SECOND );
	QCOMPARE( t.b->position(), 2.52 * SECOND );
	QCOMPARE( t.b->start(), 20.52 * SECOND );
	QCOMPARE( t.b->position() + t.b->length(), 4 * SECOND );
	QCOMPARE( t.a->start(), 10 * SECOND );

	// each side keeps one frame
	QCOMPARE( t.scene->rollLimit( t.a, t.b, 0, 10 * SECOND ), 1.44 * SECOND );
	QCOMPARE( t.scene->rollLimit( t.a, t.b, 0, -10 * SECOND ), -2.48 * SECOND );
	// and what the files hold: nothing before the start of the second one
	t.b->setStart( 1 * SECOND );
	QCOMPARE( t.scene->rollLimit( t.a, t.b, 0, -10 * SECOND ), -1 * SECOND );
}



void TestTimeline::slipShowsAnotherPart()
{
	Timeline3 t( InputBase::FFMPEG );  // files of 100 s
	t.a->setStart( 10 * SECOND );
	// dragged to the right, earlier pictures come in
	QCOMPARE( t.scene->slipStart( t.a, 4 * SECOND ), 6 * SECOND );
	QCOMPARE( t.scene->slipStart( t.a, -4 * SECOND ), 14 * SECOND );
	QCOMPARE( t.scene->slipStart( t.a, 50 * SECOND ), 0.0 );
	QCOMPARE( t.scene->slipStart( t.a, -200 * SECOND ), 98 * SECOND );
	t.scene->slip( t.a, 6 * SECOND );
	QCOMPARE( t.a->start(), 6 * SECOND );
	QCOMPARE( t.a->position(), 0.0 );
	QCOMPARE( t.a->length(), 2 * SECOND );
	// a reversed clip goes the other way
	t.a->setSpeed( -1 );
	QCOMPARE( t.scene->slipStart( t.a, 4 * SECOND ), 10 * SECOND );
}




void TestTimeline::jumpsStopAtTheZone()
{
	Timeline3 t;
	const double frame = SECOND / 25, margin = frame / 4;
	// the stops of the clips, from the start to the end
	auto stops = [&]() {
		QStringList list;
		double pts = 0;
		for ( int i = 0; i < 40; ++i ) {
			double next = t.scene->nextEdge( pts );
			if ( next <= pts + margin )
				break;
			pts = next;
			list << QString::number( pts / SECOND, 'f', 2 );
		}
		return list.join( " " );
	};
	auto back = [&]() {
		QStringList list;
		double pts = t.scene->getDuration() - frame;
		for ( int i = 0; i < 40 && pts > margin; ++i ) {
			pts = t.scene->previousEdge( pts );
			// the picture shown there: the jumps back aim a quarter of it further
			list << QString::number( qRound( (pts - margin) / frame ) * frame / SECOND, 'f', 2 );
		}
		return list.join( " " );
	};
	QCOMPARE( stops(), QString( "1.00 2.00 3.00 4.00 5.00 6.00 7.00 8.00 8.96" ) );

	// I at 2.52 s and O pressed on the picture at 7.48 s
	t.scene->setZoneIn( 2.52 * SECOND );
	t.scene->setZoneOut( 7.48 * SECOND + frame );
	QCOMPARE( stops(), QString( "1.00 2.00 2.52 3.00 4.00 5.00 6.00 7.00 7.48 8.00 8.96" ) );
	QCOMPARE( back(), QString( "8.00 7.48 7.00 6.00 5.00 4.00 3.00 2.52 2.00 1.00 0.00" ) );

	// only the bounds which are set, and nothing after the end
	t.scene->clearZone();
	t.scene->setZoneIn( 2.52 * SECOND );
	QCOMPARE( stops(), QString( "1.00 2.00 2.52 3.00 4.00 5.00 6.00 7.00 8.00 8.96" ) );
	t.scene->clearZone();
	t.scene->setZoneIn( 20 * SECOND );
	QCOMPARE( stops(), QString( "1.00 2.00 3.00 4.00 5.00 6.00 7.00 8.00 8.96" ) );
}
