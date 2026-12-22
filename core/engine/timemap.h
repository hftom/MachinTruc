#ifndef TIMEMAP_H
#define TIMEMAP_H

#include <QList>



// How fast a clip goes through its file, as it plays: a speed (always positive, the
// direction is the clip's) which may change along the clip. Times are in the
// clip's own time, 0 being its first picture; the speed is that of the file per
// second of the timeline. Between two keys the speed changes linearly, before
// the first one and after the last one it stays what it is there, so that every
// time has a meaning (a clip can be made longer than its keys).
//
// What a clip needs from it is the length of file used by a stretch of the clip
// (span), and the other way round (timeOfSpan).
class TimeMap
{
public:
	struct Key {
		Key( double t = 0, double s = 1 ) : time( t ), speed( s ) {}
		double time;
		double speed;
	};

	// the smallest speed, the one which the clip speed menu stops at
	static const double MINSPEED;

	TimeMap() : constant( 1 ) {}
	explicit TimeMap( double speed ) : constant( speed ) {}

	bool isConstant() const { return keys.isEmpty(); }
	// the speed of a clip which has the same one all along, also the one of the first key
	double constantSpeed() const { return isConstant() ? constant : keys.first().speed; }
	void setConstant( double speed );
	// at least two keys, the first one at time 0, in order of time; speeds are kept above MINSPEED
	void setKeys( const QList<Key> &list );
	QList<Key> keyList() const { return keys; }

	double speedAt( double t ) const;
	// the length of file between the times t0 and t1 of the clip, negative if t1 < t0
	double span( double t0, double t1 ) const;
	// the time of the clip, from its first picture, at which a length s of file was used;
	// before it (negative) if s is, the speed of the first key going on
	double timeOfSpan( double s ) const;
	// the first d of the clip are taken off (d < 0: made longer on that side)
	void trimHead( double d );

private:
	// the file used from 0 to t
	double used( double t ) const;

	double constant;
	QList<Key> keys;
};

#endif // TIMEMAP_H
