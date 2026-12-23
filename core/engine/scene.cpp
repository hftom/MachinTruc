#include <QUuid>
#include <QDebug>

#include "engine/util.h"
#include "engine/scene.h"
#include "engine/filtercollection.h"



Scene::Scene( Profile p )
	: profile( p ),
	asSource( NULL ),
	zoneIn( -1 ),
	zoneOut( -1 )
{
}



Scene::~Scene()
{
	drain();
	if ( asSource )
		asSource->release();
	foreach ( ScenePlayer *p, players )
		p->pScene = NULL;
	while ( tracks.count() )
		delete tracks.takeFirst();
}



// The effects of a clip, and of its transition.
static QList<Filter*> clipFilters( Clip *c )
{
	QList<Filter*> list;
	for ( int i = 0; i < c->videoFilters.count(); ++i )
		list.append( c->videoFilters.at( i ).data() );
	for ( int i = 0; i < c->audioFilters.count(); ++i )
		list.append( c->audioFilters.at( i ).data() );
	if ( c->getTransition() ) {
		if ( c->getTransition()->getVideoFilter() )
			list.append( c->getTransition()->getVideoFilter().data() );
		if ( c->getTransition()->getAudioFilter() )
			list.append( c->getTransition()->getAudioFilter().data() );
	}
	return list;
}



void Scene::animationKeysToAlign( const Profile &p, int &moved, int &merged )
{
	moved = merged = 0;
	double oldDuration = profile.getVideoFrameDuration();
	double newDuration = p.getVideoFrameDuration();
	if ( oldDuration == newDuration )
		return;

	for ( int i = 0; i < tracks.count(); ++i ) {
		for ( int j = 0; j < tracks.at(i)->clipCount(); ++j ) {
			Clip *c = tracks.at(i)->clipAt( j );
			QList<Filter*> filters = clipFilters( c );
			for ( int k = 0; k < filters.count(); ++k ) {
				Filter *f = filters[k];
				// the clip and its effects are put on the frames of the new rate
				Filter::AnimationRemap r = f->remapAnimations( oldDuration, f->getLength(), newDuration, nearestPTS( f->getLength(), newDuration ),
						nearestPTS( c->position(), newDuration ) + f->getPositionOffset(), false );
				moved += r.moved;
				merged += r.merged;
			}
		}
	}
}



bool Scene::setProfile( Profile &p )
{
	// the composer reads the profile, the tracks and the clips under this lock
	QMutexLocker ml( &mutex );
	bool ok = true;
	double duration = profile.getVideoFrameDuration();
	double oldDuration = duration;
	profile = p;
	double margin = profile.getVideoFrameDuration() / 4.0;
	
	if ( duration != profile.getVideoFrameDuration() ) {
		duration = profile.getVideoFrameDuration();
		for ( int i = 0; i < tracks.count(); ++i ) {
			Track *t = tracks.at(i);
			for ( int j = 0; j < t->clipCount(); ++j ) {
				Clip *c = t->clipAt( j );
				QList<Filter*> filters = clipFilters( c );
				QList<double> oldLengths;
				for ( int k = 0; k < filters.count(); ++k )
					oldLengths.append( filters[k]->getLength() );
				c->setFrameDuration( duration );
				double newPos = nearestPTS( c->position(), duration );
				if ( !c->getTransition() && j > 0 ) {
					Clip *prev = t->clipAt( j - 1 );
					if ( newPos < prev->position() + prev->length() - margin )
						newPos = prev->position() + prev->length();
					c->setPosition( newPos );
				}
				else if ( canMove( c, c->length(), newPos, i ) )
					move( c, i, newPos, i );
				else
					ok = false;

				// the keys of the animations go to the frames of the new rate
				for ( int k = 0; k < filters.count(); ++k )
					filters[k]->remapAnimations( oldDuration, oldLengths[k], duration, filters[k]->getLength(),
							filters[k]->getPosition() + filters[k]->getPositionOffset(), true );
			}
		}
	}
	
	return ok;
}



void Scene::setZoneIn( double pts )
{
	zoneIn = qMax( pts, 0.0 );
	if ( zoneOut >= 0 && zoneOut <= zoneIn + profile.getVideoFrameDuration() / 2.0 )
		zoneOut = -1;
}



void Scene::setZoneOut( double end )
{
	zoneOut = end;
	if ( zoneIn >= 0 && zoneOut <= zoneIn + profile.getVideoFrameDuration() / 2.0 )
		zoneIn = -1;
}



bool Scene::getZone( double &start, double &end )
{
	if ( zoneIn < 0 && zoneOut < 0 )
		return false;

	double duration = getDuration();
	start = zoneIn >= 0 ? zoneIn : 0;
	end = zoneOut >= 0 ? qMin( zoneOut, duration ) : duration;
	return end > start + profile.getVideoFrameDuration() / 2.0;
}



double Scene::getDuration()
{
	double duration = 0;
	int count = tracks.count();
	for ( int i = 0; i < count; ++i ) {
		Track *t = tracks.at(i);
		if ( !t->clipCount() )
			continue;
		Clip *c = t->clipAt( t->clipCount() - 1 );
		double d = c->position() + c->length();
		if ( d > duration )
			duration = d;
	}
	
	return duration;
}
	

	
Clip* Scene::createClip( Source *src, double posInTrackPTS, double strt, double len )
{
	Clip *clip = new Clip( src, posInTrackPTS, strt, len );
	clip->setFrameDuration( profile.getVideoFrameDuration() );
	return clip;
}



void Scene::setClipState( Clip *clip, const ClipState &state )
{
	QMutexLocker ml( &mutex );
	clip->setState( state );
	forgetInput( clip );
	changed();
}



Clip* Scene::duplicateClip(Clip *c)
{
	Clip *nc = createClip( c->getSource(), c->position(), c->start(), c->length() );
	nc->setFrameDuration( profile.getVideoFrameDuration() );
	nc->setSpeed( c->getSpeed() );
	nc->setTimeMap( c->getTimeMap() );
	nc->setSpeedBlend( c->speedBlend() );
	nc->setSpeedFlow( c->speedFlow() );
	nc->setAudioMuted( c->audioMuted() );
	nc->setVideoMuted( c->videoMuted() );
	Transition *t = c->getTransition();
	// its own transition: the copy is not tied to the original
	nc->setTransition( t ? t->clone() : NULL );
	
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	for ( int i = 0; i < c->videoFilters.count(); ++i ) {
		QSharedPointer<GLFilter> f = c->videoFilters.at( i );
		for ( int j = 0; j < fc->videoFilters.count(); ++j ) {
			if ( fc->videoFilters[ j ].identifier == f->getIdentifier() ) {
				QSharedPointer<Filter> nf = fc->videoFilters[ j ].create();
				GLFilter *gf = (GLFilter*)nf.data();
				// the parameters of its text first, the values are copied by their places
				if ( nf->getIdentifier() == "GLCustom" ) {
					GLCustom *gc = (GLCustom*)gf;
					gc->setCustomParams( ((GLCustom*)f.data())->shaderText() );
				}
				f->duplicateFilter( nf );
				if ( nf->getIdentifier() == "GLStabilize"  ) {
					GLStabilize *gs = (GLStabilize*)gf;
					gs->setSource( nc->getSource() );
				}
				nc->videoFilters.append( nf.staticCast<GLFilter>() );
				break;
			}
		}
	}
	for ( int i = 0; i < c->audioFilters.count(); ++i ) {
		QSharedPointer<AudioFilter> f = c->audioFilters.at( i );
		for ( int j = 0; j < fc->audioFilters.count(); ++j ) {
			if ( fc->audioFilters[ j ].identifier == f->getIdentifier() ) {
				QSharedPointer<Filter> nf = fc->audioFilters[ j ].create();
				f->duplicateFilter( nf );
				nc->audioFilters.append( nf.staticCast<AudioFilter>() );
				break;
			}
		}
	}
	
	return nc;
}



bool Scene::canSplitClip(Clip *clip, int track, double pts)
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	pts = nearestPTS( pts, profile.getVideoFrameDuration() );
	
	double start = clip->position();
	if (clip->getTransition()) {
		start += clip->getTransition()->length();
	}
	double end = clip->position() + clip->length();
	Track *t = tracks.at(track);
	int cc = t->clipCount();
	int index = t->indexOf(clip);
	if (index > -1 && index < cc - 1) {
		Clip *next = t->clipAt(index + 1);
		if (next->getTransition()) {
			end -= next->getTransition()->length() + profile.getVideoFrameDuration();
		}
	}

	return (pts > start + profile.getVideoFrameDuration() - margin 
			&& pts < end - profile.getVideoFrameDuration() + margin );
}



Clip* Scene::sceneSplitClip( Clip *clip, int track, double pts )
{
	pts = nearestPTS( pts, profile.getVideoFrameDuration() );
	
	double start = clip->position();
	if (clip->getTransition()) {
		start += clip->getTransition()->length();
	}
	double end = clip->position() + clip->length();
	Track *t = tracks.at(track);
	int cc = t->clipCount();
	int index = t->indexOf(clip);
	Transition *tail = NULL;
	Clip *next = NULL;
	if (index > -1 && index < cc - 1) {
		next = t->clipAt(index + 1);
		if (next->getTransition()) {
			end -= next->getTransition()->length() + profile.getVideoFrameDuration();
			tail = new Transition(next->getTransition());
		}
	}

	double oldLength = clip->length();
	double newLength = pts - clip->position();
	// the part which comes second is the end of the file of a clip which plays forward, the beginning of it
	// of one which is reversed (which is the one the first part loses); at the speed of the clip there, and as fast
	bool timed = clip->getSource()->isTimed();
	double oldStart = clip->start();
	TimeMap secondMap = clip->getTimeMap();
	secondMap.trimHead( newLength );
	double secondStart = oldStart;
	if ( timed && clip->getSpeed() >= 0 )
		secondStart = oldStart + clip->sourceSpan( 0, newLength );
	else if ( !timed )
		secondStart = oldStart + newLength;
	
	resize( clip, newLength, track );
	Clip *nc = createClip( clip->getSource(), pts, secondStart, oldLength - newLength );
	nc->setSpeed( clip->getSpeed() );
	nc->setTimeMap( secondMap );
	nc->setSpeedBlend( clip->speedBlend() );
	nc->setSpeedFlow( clip->speedFlow() );
	double newPos = nc->position();
	nc->setPosition( newPos );
	nc->setAudioMuted( clip->audioMuted() );
	nc->setVideoMuted( clip->videoMuted() );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	for ( int i = 0; i < clip->videoFilters.count(); ++i ) {
		QSharedPointer<GLFilter> f = clip->videoFilters.at( i );
		for ( int j = 0; j < fc->videoFilters.count(); ++j ) {
			if ( fc->videoFilters[ j ].identifier == f->getIdentifier() ) {
				QSharedPointer<Filter> nf = fc->videoFilters[ j ].create();
				GLFilter *gf = (GLFilter*)nf.data();
				if ( nf->getIdentifier() == "GLCustom" ) {
					GLCustom *gc = (GLCustom*)gf;
					gc->setCustomParams( ((GLCustom*)f.data())->shaderText() );
				}
				else if ( nf->getIdentifier() == "GLStabilize"  ) {
					GLStabilize *gs = (GLStabilize*)gf;
					gs->setSource( nc->getSource() );
				}
				f->splitParameters( gf, newLength );
				nf->setPosition( nc->position() );
				nf->setLength( nc->length() );
				nc->videoFilters.append( nf.staticCast<GLFilter>() );
				break;
			}
		}
	}
	for ( int i = 0; i < clip->audioFilters.count(); ++i ) {
		QSharedPointer<AudioFilter> f = clip->audioFilters.at( i );
		for ( int j = 0; j < fc->audioFilters.count(); ++j ) {
			if ( fc->audioFilters[ j ].identifier == f->getIdentifier() ) {
				QSharedPointer<Filter> nf = fc->audioFilters[ j ].create();
				AudioFilter *af = (AudioFilter*)nf.data();
				f->splitParameters( af, newLength );
				nf->setPosition( nc->position() );
				nf->setLength( nc->length() );
				nc->audioFilters.append( nf.staticCast<AudioFilter>() );
				break;
			}
		}
	}
	addClip( nc, track );
	if (tail) {
		next->setTransition(tail);
	}

	return nc;
}



bool Scene::effectCanMove( Clip *clip, double &newPos, bool isVideo, int index )
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	QSharedPointer<Filter> f;
	if ( isVideo )
		f = clip->videoFilters.at( index );
	else
		f = clip->audioFilters.at( index );

	if ( f->getSnap() == Filter::SNAPSTART || f->getSnap() == Filter::SNAPEND )
		return false;

	newPos = nearestPTS( newPos, profile.getVideoFrameDuration() );
	if ( newPos < clip->position() - margin )
		newPos = clip->position();
	if ( newPos + f->getLength() > clip->position() + clip->length() + margin )
		newPos = clip->position() + clip->length() - f->getLength();
	
	return true;
}



void Scene::effectMove( Clip *clip, double newPos, bool isVideo, int index )
{
	QSharedPointer<Filter> f;
	if ( isVideo )
		f = clip->videoFilters.at( index );
	else
		f = clip->audioFilters.at( index );

	f->setPositionOffset( newPos - f->getPosition() );
	if ( f->getSnap() == Filter::SNAPALL && f->getPositionOffset() != 0 )
		f->setSnap( Filter::SNAPNONE );
}



bool Scene::effectCanResizeStart( Clip *clip, double &newPos, double endPos, bool isVideo, int index )
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	QSharedPointer<Filter> f;
	if ( isVideo )
		f = clip->videoFilters.at( index );
	else
		f = clip->audioFilters.at( index );
	
	if ( f->getSnap() == Filter::SNAPSTART )
		return false;
	
	newPos = nearestPTS( newPos, profile.getVideoFrameDuration() );
	if ( newPos < clip->position() - margin )
		newPos = clip->position();
	if ( endPos - newPos < profile.getVideoFrameDuration() )
		newPos = endPos - profile.getVideoFrameDuration();
	
	return true;
}



void Scene::effectResizeStart( Clip *clip, double newPos, double newLength, bool isVideo, int index )
{
	QSharedPointer<Filter> f;
	if ( isVideo )
		f = clip->videoFilters.at( index );
	else
		f = clip->audioFilters.at( index );
	
	f->setPositionOffset( newPos - f->getPosition() );
	f->setLength( newLength );
	if ( f->getSnap() == Filter::SNAPALL && f->getLength() != clip->length() )
		f->setSnap( Filter::SNAPNONE );
	else if ( f->getSnap() == Filter::SNAPNONE && f->getLength() == clip->length() )
		f->setSnap( Filter::SNAPALL );
}



bool Scene::effectCanResize( Clip *clip, double &newLength, bool isVideo, int index )
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	QSharedPointer<Filter> f;
	if ( isVideo )
		f = clip->videoFilters.at( index );
	else
		f = clip->audioFilters.at( index );
	
	if ( f->getSnap() == Filter::SNAPEND )
		return false;
	
	newLength = nearestPTS( newLength, profile.getVideoFrameDuration() );
	if ( f->getPositionOffset() + newLength > clip->length() + margin )
		newLength = clip->length() - f->getPositionOffset();
	if ( newLength < profile.getVideoFrameDuration() )
		newLength = profile.getVideoFrameDuration();
	
	return true;
}



void Scene::effectResize( Clip *clip, double newLength, bool isVideo, int index )
{
	QSharedPointer<Filter> f;
	if ( isVideo )
		f = clip->videoFilters.at( index );
	else
		f = clip->audioFilters.at( index );
	
	f->setLength( newLength );
	if ( f->getSnap() == Filter::SNAPALL && f->getLength() != clip->length() )
		f->setSnap( Filter::SNAPNONE );
	else if ( f->getSnap() == Filter::SNAPNONE && f->getLength() == clip->length() )
		f->setSnap( Filter::SNAPALL );
}
	


bool Scene::canResizeStart( Clip *clip, double &newPos, double endPos, int track )
{
	QMutexLocker ml( &mutex );
	newPos = nearestPTS( newPos, profile.getVideoFrameDuration() );
	double newLength = endPos - newPos;
	double start = clip->getSource()->getProfile().getStreamStartTime();
	double end = clip->getSource()->getProfile().getStreamStartTime() + clip->getSource()->getProfile().getStreamDuration();
	if ( newLength < profile.getVideoFrameDuration() )
		return false;
	if ( clip->getSpeed() < 0 ) {
		if ( clip->getSource()->isTimed() && clip->start() + clip->sourceSpan( clip->length() - newLength, clip->length() ) > end )
			return false;
	}
	else {
		if ( clip->getSource()->isTimed() && clip->start() + clip->sourceSpan( 0, newPos - clip->position() ) < start )
			return false;
	}
	
	return checkPlacement( clip, track, newPos, newLength );
}


	
void Scene::resizeStart( Clip *clip, double newPos, double newLength, int track )
{
	QMutexLocker ml( &mutex );
	
	if ( clip->position() == newPos && clip->length() == newLength )
		return;
	
	double margin = profile.getVideoFrameDuration() / 4.0;
	int insert, self = 0;
	Track *t = tracks.at(track);
	insert = t->clipCount();
	for ( int i = 0; i < t->clipCount(); ++i ) {
		Clip *c = t->clipAt( i );
		if ( c == clip ) {
			++self;
			continue;
		}
		if ( newPos < c->position() ) {
			insert = i;
			break;
		}
	}
				
	insert -= self;
	double old = clip->position();
	removeTransitions( clip, track, track, insert, newPos, newLength, margin );
	t->removeClip( clip );
	t->insertClipAt( clip, insert );
	if ( clip->getSource()->isTimed() && clip->getSpeed() >= 0 )
		clip->setStart( clip->start() + clip->sourceSpan( 0, clip->length() - newLength ) );
	clip->trimHead( clip->length() - newLength );
	clip->setLength( newLength );
	clip->setPosition( newPos );
	updateTransitions( clip, track, margin );
	forgetInput( clip );
	changed( qMin( old, clip->position() ), qMax( old, clip->position() ) );
}



QList<Clip*> Scene::rippleFollowers( Clip *clip, int track, bool allTracks, QList<int> &ltracks )
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	double end = clip->position() + clip->length();
	QList<Clip*> list;
	ltracks.clear();
	for ( int i = 0; i < tracks.count(); ++i ) {
		Track *t = tracks.at(i);
		int first = t->clipCount();
		if ( i == track )
			first = t->indexOf( clip ) + 1;
		else if ( allTracks ) {
			for ( int j = 0; j < t->clipCount(); ++j ) {
				Clip *c = t->clipAt( j );
				Clip *previous = j > 0 ? t->clipAt( j - 1 ) : NULL;
				if ( c->position() > end - margin && !(previous && previous->position() + previous->length() > c->position() + margin) ) {
					first = j;
					break;
				}
			}
		}
		for ( int j = first; j < t->clipCount(); ++j ) {
			list.append( t->clipAt( j ) );
			ltracks.append( i );
		}
	}
	return list;
}



double Scene::rippleLimit( const QList<Clip*> &followers, const QList<int> &ltracks, int track, double delta )
{
	if ( delta >= 0 )
		return delta;
	int done = -1;
	for ( int i = 0; i < followers.count(); ++i ) {
		int t = ltracks[i];
		// the first follower of each other track
		if ( t == track || t == done )
			continue;
		done = t;
		int index = tracks.at(t)->indexOf( followers[i] );
		double room = followers[i]->position();
		if ( index > 0 ) {
			Clip *previous = tracks.at(t)->clipAt( index - 1 );
			room -= previous->position() + previous->length();
		}
		delta = qMax( delta, -qMax( room, 0.0 ) );
	}
	return delta;
}



double Scene::rippleDeleteDelta( Clip *clip, int track )
{
	Track *t = tracks.at(track);
	int index = t->indexOf( clip );
	double start = clip->position();
	double end = start + clip->length();
	// not the part shared with a transition
	if ( index > 0 )
		start = qMax( start, t->clipAt( index - 1 )->position() + t->clipAt( index - 1 )->length() );
	if ( index < t->clipCount() - 1 )
		end = qMin( end, t->clipAt( index + 1 )->position() );
	// nearestPTS only rounds positive times
	return -nearestPTS( qMax( end - start, 0.0 ), profile.getVideoFrameDuration() );
}



void Scene::shiftClips( const QList<Clip*> &clips, double delta )
{
	QMutexLocker ml( &mutex );
	foreach ( Clip *c, clips ) {
		c->setPosition( nearestPTS( c->position() + delta, profile.getVideoFrameDuration() ) );
		forgetInput( c );
	}
	changed();
}



double Scene::minLength( Clip *clip, int track )
{
	double frame = profile.getVideoFrameDuration();
	Track *t = tracks.at(track);
	int index = t->indexOf( clip );
	// the transitions keep their length
	double shared = 0;
	if ( index > 0 )
		shared += qMax( t->clipAt( index - 1 )->position() + t->clipAt( index - 1 )->length() - clip->position(), 0.0 );
	if ( index < t->clipCount() - 1 )
		shared += qMax( clip->position() + clip->length() - t->clipAt( index + 1 )->position(), 0.0 );
	return qMax( nearestPTS( shared, frame ), frame );
}



double Scene::maxLength( Clip *clip, bool atStart )
{
	// pictures and generators last as long as wanted
	if ( !clip->getSource()->isTimed() )
		return 1e15;
	double frame = profile.getVideoFrameDuration();
	double first = clip->getSource()->getProfile().getStreamStartTime();
	double last = first + clip->getSource()->getProfile().getStreamDuration();
	// the end of the file part which moves: reversed clips play it backward. What is left of the
	// file on that side is used at the speed of the clip there.
	bool movesIn = atStart == (clip->getSpeed() >= 0);
	double room = movesIn ? clip->start() - first : last - (clip->start() + clip->sourceLength());
	double max = clip->length() + clip->timeForRoom( room, atStart );
	return qint64( (max + frame / 4.0) / frame ) * frame;
}



Clip* Scene::rollPartner( Clip *clip, int track, bool atStart )
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	Track *t = tracks.at(track);
	int index = t->indexOf( clip );
	int left = atStart ? index - 1 : index;
	if ( index < 0 || left < 0 || left + 1 >= t->clipCount() )
		return NULL;
	Clip *a = t->clipAt( left ), *b = t->clipAt( left + 1 );
	if ( a->position() + a->length() < b->position() - margin )
		return NULL;
	return atStart ? a : b;
}



double Scene::rollLimit( Clip *left, Clip *right, int track, double delta )
{
	double frame = profile.getVideoFrameDuration();
	double most = qMin( maxLength( left, false ) - left->length(), right->length() - minLength( right, track ) );
	double least = qMax( minLength( left, track ) - left->length(), right->length() - maxLength( right, true ) );
	delta = qBound( qMin( least, 0.0 ), delta, qMax( most, 0.0 ) );
	// whole frames, nearestPTS only rounding positive times
	return delta < 0 ? -nearestPTS( -delta, frame ) : nearestPTS( delta, frame );
}



void Scene::roll( Clip *left, Clip *right, double delta )
{
	trimClip( left, false, left->length() + delta );
	trimClip( right, true, right->length() - delta );
	shiftClips( QList<Clip*>() << right, delta );
}



double Scene::slipStart( Clip *clip, double delta )
{
	if ( !clip->getSource()->isTimed() )
		return clip->start();
	double used = clip->sourceLength();
	double first = clip->getSource()->getProfile().getStreamStartTime();
	double last = first + clip->getSource()->getProfile().getStreamDuration() - used;
	double move = delta < 0 ? -nearestPTS( -delta, profile.getVideoFrameDuration() ) : nearestPTS( delta, profile.getVideoFrameDuration() );
	return qBound( first, clip->start() - clip->sourceShift( move ), qMax( first, last ) );
}



void Scene::slip( Clip *clip, double newStart )
{
	QMutexLocker ml( &mutex );
	clip->setStart( newStart );
	forgetInput( clip );
	changed();
}



bool Scene::canTrim( Clip *clip, int track, bool atStart, double &newLength, bool allTracks )
{
	double frame = profile.getVideoFrameDuration();
	double margin = frame / 4.0;
	newLength = qMax( nearestPTS( qMax( newLength, 0.0 ), frame ), minLength( clip, track ) );
	// no further than what the file holds
	if ( newLength > maxLength( clip, atStart ) + margin )
		newLength = maxLength( clip, atStart );

	QList<int> ltracks;
	QList<Clip*> followers = rippleFollowers( clip, track, allTracks, ltracks );
	double delta = rippleLimit( followers, ltracks, track, newLength - clip->length() );
	newLength = clip->length() + delta;
	return newLength > margin;
}



void Scene::trimClip( Clip *clip, bool atStart, double newLength )
{
	QMutexLocker ml( &mutex );
	if ( clip->getSource()->isTimed() && atStart == (clip->getSpeed() >= 0) ) {
		// what is taken off the side of the beginning of the file
		double off = atStart ? clip->sourceSpan( 0, clip->length() - newLength ) : clip->sourceSpan( newLength, clip->length() );
		clip->setStart( clip->start() + off );
	}
	if ( atStart )
		clip->trimHead( clip->length() - newLength );
	clip->setLength( newLength );
	forgetInput( clip );
	changed();
}



bool Scene::canResize( Clip *clip, double &newLength, int track )
{
	double frame = profile.getVideoFrameDuration();
	newLength = nearestPTS( newLength, frame );
	double start = clip->getSource()->getProfile().getStreamStartTime();
	double end = clip->getSource()->getProfile().getStreamStartTime() + clip->getSource()->getProfile().getStreamDuration();
	double margin = frame / 4.0;
	if ( newLength < frame ) {
		return false;
	}
	bool timed = clip->getSource()->isTimed();
	// the part of the file which the clip would go through, so that it does not go out of the file
	auto outOfFile = [&]( double length ) {
		if ( !timed )
			return false;
		if ( clip->getSpeed() < 0 )
			return clip->start() + clip->sourceSpan( length, clip->length() ) < start;
		return clip->start() + clip->sourceLength( length ) > end + margin;
	};
	// a clip which goes to the end of its file is made longer or shorter by a speed: the length rounded to the
	// picture above may be a little more than what is left of the file, the one below fits
	if ( outOfFile( newLength ) && newLength - frame >= frame && !outOfFile( newLength - frame ) )
		newLength -= frame;
	if ( outOfFile( newLength ) ) {
		qDebug() << "canResize: clip" << ( clip->getSpeed() < 0 ? "start would be before stream start" : "end would be after stream end" );
		return false;
	}
	
	return checkPlacement( clip, track, clip->position(), newLength );
}



void Scene::resize( Clip *clip, double newLength, int track )
{
	QMutexLocker ml( &mutex );
	
	if ( clip->length() == newLength )
		return;
	
	double margin = profile.getVideoFrameDuration() / 4.0;
	removeTransitions( clip, track, track, tracks.at(track)->indexOf( clip ), clip->position(), newLength, margin );
	double old = clip->position() + clip->length();
	if ( clip->getSource()->isTimed() && clip->getSpeed() < 0 )
		clip->setStart( clip->start() + clip->sourceSpan( newLength, clip->length() ) );
	clip->setLength( newLength );
	updateTransitions( clip, track, margin );
	forgetInput( clip );
	changed( qMin( old, clip->position() + clip->length() ), qMax( old, clip->position() + clip->length() ) );
}



bool Scene::canMove( Clip *clip, double clipLength, double &newPos, int newTrack )
{
	newPos = nearestPTS( newPos, profile.getVideoFrameDuration() );
	return checkPlacement( clip, newTrack, newPos, clipLength );
}



void Scene::move( Clip *clip, int clipTrack, double newPos, int newTrack )
{
	QMutexLocker ml( &mutex );
	
	if ( clip->position() == newPos && clipTrack == newTrack )
		return;
	
	double margin = profile.getVideoFrameDuration() / 4.0;
	int insert, self = 0;
	Track *t = tracks.at(newTrack);
	insert = t->clipCount();
	for ( int i = 0; i < t->clipCount(); ++i ) {
		Clip *c = t->clipAt( i );
		if ( c == clip ) {
			++self;
			continue;
		}
		if ( newPos < c->position() ) {
			insert = i;
			break;
		}
	}
			
	insert -= self;
	removeTransitions( clip, clipTrack, newTrack, insert, newPos, clip->length(), margin );
	tracks.at(clipTrack)->removeClip( clip );
	t->insertClipAt( clip, insert );
	clip->setPosition( newPos );
	updateTransitions( clip, newTrack, margin );
	forgetInput( clip );
	changed();
}



bool Scene::canMoveMulti( Clip *clip, double clipLength, double &newPos, int track )
{
	newPos = nearestPTS( newPos, profile.getVideoFrameDuration() );
	double margin = profile.getVideoFrameDuration() / 4.0;
	Track *t = tracks.at(track);
	int count = t->clipCount();
	
	if ( newPos >= clip->position() )
		return true;

	if ( t->clipAt( 0 ) == clip )
		return true;
	
	Clip *c = NULL;
	int k = 0;
	while ( k < count ) {
		c = t->clipAt( k );
		// find clip
		if ( c == clip ) {
			break;
		}
		++k;
	}
	if ( k == count )
		return false;
	
	int clipIndex = k;
	c = t->clipAt( --k );
	if ( newPos - margin < c->position() )
			return false;
	// we are clipB, we can't end before clipA
	if ( newPos + clipLength < c->position() + c->length() - margin )
		return false;
	// we can't overlap with clip before clipA
	if ( --k >= 0 ) {
		Clip *prevA = t->clipAt( k );
		if ( newPos < prevA->position() + prevA->length() - margin )
			return false; 
	}
	// and clipC can't overlap with clipA
	if ( clipIndex < count - 1 ) {
		Clip *clipC = t->clipAt( clipIndex + 1 );
		// clipC has moved with us, calculate its new position
		double cpos = clipC->position() + ( newPos - clip->position() );
		if ( cpos < c->position() + c->length() - margin ) {
			newPos = c->position() + c->length() + clip->position() - clipC->position();
			return true;
		}
	}
	
	return true;
}



QList<Clip*> Scene::firstClipsFrom( double pts )
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	QList<Clip*> list;
	for ( int i = 0; i < tracks.count(); ++i ) {
		Clip *first = NULL;
		for ( int j = 0; j < tracks.at(i)->clipCount(); ++j ) {
			Clip *c = tracks.at(i)->clipAt( j );
			if ( c->position() > pts - margin ) {
				first = c;
				break;
			}
		}
		list.append( first );
	}
	return list;
}



bool Scene::canMoveAllTracks( Clip *clip, int track, double &newPos )
{
	newPos = qMax( nearestPTS( newPos, profile.getVideoFrameDuration() ), 0.0 );
	double delta = newPos - clip->position();
	QList<Clip*> firsts = firstClipsFrom( clip->position() );

	for ( int i = 0; i < tracks.count(); ++i ) {
		if ( i == track || !firsts[i] )
			continue;
		int index = tracks.at(i)->indexOf( firsts[i] );
		if ( index > 0 ) {
			Clip *previous = tracks.at(i)->clipAt( index - 1 );
			// 0 if they already overlap
			double limit = qMin( previous->position() + previous->length() - firsts[i]->position(), 0.0 );
			delta = qMax( delta, limit );
		}
	}

	newPos = clip->position() + delta;
	// the track of the clip, as when it moves alone
	return canMoveMulti( clip, clip->length(), newPos, track );
}



void Scene::moveMulti( Clip *clip, int clipTrack, double newPos )
{
	QMutexLocker ml( &mutex );
	
	if ( clip->position() == newPos )
		return;
	
	double delta = newPos - clip->position();
	double margin = profile.getVideoFrameDuration() / 4.0;
	Track *t = tracks.at(clipTrack);
	int count = t->clipCount();
	int clipIndex = 0;
	int k = 0;
	while ( k < count ) {
		Clip *c = t->clipAt( k );
		// find clip
		if ( c == clip ) {
			clipIndex = k;
			break;
		}
		++k;
	}

	removeTransitions( clip, clipTrack, clipTrack, clipIndex, newPos, clip->length(), margin, true );
	clip->setPosition( clip->position() + delta );
	while ( ++k < count ) {
		Clip *c = t->clipAt( k );
		c->setPosition( c->position() + delta );
	}
	updateTransitions( clip, clipTrack, margin );
	forgetInput( clip );
	
	changed();
}

	
	
bool Scene::checkPlacement( Clip *clip, int track, double clipPos, double clipLength )
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	Track *t = tracks.at(track);
	int count = t->clipCount();
	
	// no clip in track yet
	if ( !count )
		return true;
	if ( count == 1 && t->clipAt( 0 ) == clip )
		return true;
	
	Clip *c = NULL;
	int k = 0;
	while ( k < count ) {
		c = t->clipAt( k );
		// obviously, don't check clip against itself
		if ( clip && c == clip ) {
			++k;
			continue;
		}
		// Track is ordered by Clip::position()
		// so 2 clips can't start at same pts on the same track.
		if ( qAbs( c->position() - clipPos ) < margin )
			return false;
		if ( !clipLessThan( margin, c->position(), c->length(), clipPos ) )
			break;
		++k;
	}
	// we are the last clip in track and don't overlap with anything
	if ( k == count )
		return true;
	// we are clipA
	if ( c && clipPos < c->position() ) {
		// we can't end after clipB
		if ( c->position() + c->length() < clipPos + clipLength - margin )
			return false;
		// and we can't overlap with clipC
		int j = k + 1;
		while ( j < count ) {
			Clip *next = t->clipAt( j++ );
			if ( clip && next == clip )
				continue;
			if ( next->position() < clipPos + clipLength - margin )
				return false;
			break;
		}
	}
	else {
		// we are clipB, we can't end before clipA
		if ( clipPos + clipLength < c->position() + c->length() - margin )
			return false;
		int j = k + 1;
		while ( j < count ) {
			Clip *next = t->clipAt( j++ );
			if ( clip && next == clip )
				continue;
			// clipC can't overlap with clipA
			if ( next->position() < c->position() + c->length() - margin )
				return false;
			// we can't end after clipC
			if ( next->position() + next->length() < clipPos + clipLength - margin )
				return false;
			// and we can't overlap with clipD
			if ( j < count ) {
				Clip *d = t->clipAt( j );
				if ( d->position() < clipPos + clipLength - margin )
					return false;
			}
			break;
		}
	}

	return true;
}



void Scene::updateTransitions( Clip *clip, int track, double margin )
{
	Track *t = tracks.at(track);
	int index = t->indexOf( clip );
	
	if ( index > 0 ) {
		Clip *c = t->clipAt( index - 1 );
		if ( clip->position() < c->position() + c->length() - margin )
			clip->setTransition( c->position() + c->length() - clip->position() );
	}
	if ( index < t->clipCount() - 1 ) {
		Clip *c = t->clipAt( index + 1 );
		if ( c->position() < clip->position() + clip->length() - margin )
			c->setTransition( clip->position() + clip->length() - c->position() );
	}
}



void Scene::removeTransitions( Clip *clip, int oldTrack, int newTrack, int newIndex, double clipPos, double clipLength, double margin, bool multi )
{
	Track *ot = tracks.at(oldTrack);

	int index = ot->indexOf( clip );
	if ( newTrack != oldTrack || index != newIndex ) {
		clip->removeTransition();
		if ( index < ot->clipCount() - 1 ) {
			Clip *c = ot->clipAt( index + 1 );
			c->removeTransition();
		}
	}
	else {
		if ( !multi && index < ot->clipCount() - 1 ) {
			Clip *c = ot->clipAt( index + 1 );
			if ( clipPos + clipLength - margin < c->position() )
				c->removeTransition();
		}
		if ( index > 0 ) {
			Clip *c = ot->clipAt( index - 1 );
			if ( c->position() + c->length() - margin < clipPos )
				clip->removeTransition();
		}
	}
}


	
bool Scene::clipLessThan( double margin, double cpos, double clen, double pos )
{
	if ( (cpos + clen - pos) < margin )
		return true;
	return false;
}


	
bool Scene::collidesWith( double margin, double cpos, double pos, double len )
{
	if ( pos + len - cpos > margin )
		return true;
	return false;
}



void Scene::changed()
{
	foreach ( ScenePlayer *p, players )
		p->update = true;
}



// the clips to read are looked for again only where it is read near
void Scene::changed( double begin, double end )
{
	foreach ( ScenePlayer *p, players )
		p->update = p->update || (p->pts > begin - FORWARDLOOKUP && p->pts < end + FORWARDLOOKUP);
}



Source* Scene::source()
{
	if ( sceneId.isEmpty() )
		sceneId = QUuid::createUuid().toString().mid( 1, 36 );
	Profile p = profile;
	p.setStreamStartTime( 0 );
	p.setStreamDuration( qMax( getDuration(), profile.getVideoFrameDuration() ) );
	p.setHasVideo( true );
	p.setHasAudio( true );
	if ( !asSource ) {
		asSource = new Source( InputBase::TIMELINE, "timeline:" + sceneId, p );
		asSource->setTimeline( this );
	}
	asSource->setTimelineProfile( p );
	asSource->setDisplayName( sceneName );
	return asSource;
}



bool Scene::shows( Scene *other )
{
	foreach ( Track *t, tracks ) {
		for ( int i = 0; i < t->clipCount(); ++i ) {
			Scene *inside = t->clipAt( i )->getSource()->getTimeline();
			if ( inside && (inside == other || inside->shows( other )) )
				return true;
		}
	}
	return false;
}



void Scene::forgetInput( Clip *clip )
{
	foreach ( ScenePlayer *p, players )
		p->setInput( clip, NULL );
}



// The frames of the marked zone where jumping from edge to edge stops: its
// first and last ones, the ones at the playhead when they were marked. Only the
// bounds which are set, and not after the end of the timeline.
QList<double> Scene::zoneStops()
{
	QList<double> stops;
	double d = profile.getVideoFrameDuration(), last = getDuration() - d * 3.0 / 4.0;
	if ( zoneIn >= 0 && zoneIn <= last )
		stops << zoneIn;
	if ( zoneOut >= 0 && zoneOut - d <= last )
		stops << zoneOut - d;
	return stops;
}



double Scene::nextEdge(double pts)
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	double npts = 0, max = 0;
	
	for ( int i = 0; i < tracks.count(); ++i ) {
		if ( !tracks.at( i )->clipCount() )
			continue;
		Clip *c = tracks.at( i )->clipAt( tracks.at( i )->clipCount() - 1 );
		double d = c->position() + c->length();
		if ( d > max )
			max = d;
	}
	
	npts = max;
	
	for ( int i = 0; i < tracks.count(); ++i ) {
		Track *t = tracks.at( i );
		for ( int j = 0; j < t->clipCount(); ++j ) {
			Clip *c = t->clipAt( j );
			double pos = c->position() - margin;
			if ( pos > pts && pos < npts ) {
				npts = pos + margin;
			}
			else {
				pos += c->length();
				if ( pos > pts && pos < npts ) {
					npts = pos + margin;
				}
			}
		}
	}
	
	npts = (qAbs(npts - max) < 1) ? max - profile.getVideoFrameDuration() : npts;
	foreach ( double stop, zoneStops() ) {
		if ( stop > pts + margin && stop < npts )
			npts = stop;
	}
	return npts;
}



double Scene::previousEdge(double pts)
{
	double margin = profile.getVideoFrameDuration() / 4.0;
	double npts = 0;
	
	for ( int i = 0; i < tracks.count(); ++i ) {
		Track *t = tracks.at( i );
		for ( int j = t->clipCount() -1; j > -1; --j ) {
			Clip *c = t->clipAt( j );
			double pos = c->position() + c->length() + margin;
			if ( pos < pts && pos > npts ) {
				npts = pos;
			}
			else {
				pos -= c->length();
				if ( pos < pts && pos > npts ) {
					npts = pos;
				}
			}
		}
	}
	
	foreach ( double stop, zoneStops() ) {
		if ( stop < pts - margin && stop > npts )
			npts = stop;
	}
	
	return npts;
}


	
void Scene::addClip( Clip *clip, int track )
{
	QMutexLocker ml( &mutex );
	if ( Scene *inside = clip->getSource()->getTimeline() )
		inside->shownIn.insert( this );
	double margin = profile.getVideoFrameDuration() / 4.0;
	Track *t = tracks.at(track);
	int i = 0, cc = t->clipCount();
	while ( i < cc ) {
		Clip *c = t->clipAt( i );
		if ( clip->position() < c->position() ) {
			t->insertClipAt( clip, i );
			updateTransitions( clip, track, margin );
			changed();
			return;
		}
		++i;
	}
	t->insertClipAt( clip, i );
	updateTransitions( clip, track, margin );
}


	
bool Scene::removeClip( Clip *clip )
{
	QMutexLocker ml( &mutex );
	int i, j;
	for ( i = 0; i < tracks.count(); ++i ) {
		Track *t = tracks.at( i );
		for ( j = 0; j < t->clipCount(); ++j ) {
			if ( clip == t->clipAt( j ) ) {
				if ( j < t->clipCount() - 1 )
					t->clipAt( j + 1 )->removeTransition();
				Clip *c = t->removeClip( j );
				if ( c ) {
					forgetInput( c );
					changed();
					// don't delete clip, caller takes ownership, usefull for undo
					// delete c;
				}
				return true;
			}
		}
	}
	return false;
}



Transition* Scene::getTailTransition(Clip *clip, int track)
{
	Track *t = tracks.at(track);
	int cc = t->clipCount();
	int index = t->indexOf( clip );
	if (index > -1 && index < cc - 1) {
		return t->clipAt(index + 1)->getTransition();
	}
	return NULL;
}



Clip* Scene::getTailClip(Clip *clip, int track)
{
	Track *t = tracks.at(track);
	int cc = t->clipCount();
	int index = t->indexOf( clip );
	if (index > -1 && index < cc - 1) {
		return t->clipAt(index + 1);
	}
	return NULL;
}



void Scene::drain()
{
	QMutexLocker ml( &mutex );
	for ( int i = 0; i < tracks.count(); ++i ) {
		Track *t = tracks.at( i );
		while ( t->clipCount() ) {
			Clip *c = t->removeClip( 0 );
			forgetInput( c );
			delete c;
		}
	}
	changed();
}



bool Scene::removeTrack( int index )
{
	QMutexLocker ml( &mutex );
	if ( index < 0 || index >= tracks.count() )
		return false;
	
	if ( tracks.at(index)->clipCount() )
		return false;
	delete tracks.takeAt( index );
	changed();
	return true;
}



bool Scene::addTrack( int index )
{
	QMutexLocker ml( &mutex );
	if ( index < 0 || index > tracks.count() )
		return false;
	
	tracks.insert( index, new Track() );
	changed();
	return true;
}
