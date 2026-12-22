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
	bool operator==( const TimeMap &other ) const;
	bool operator!=( const TimeMap &other ) const { return !(*this == other); }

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



// What a clip hands to the input which reads its file, so that it can pick the pictures
// of the file which the pictures of the project show: where the clip starts in the file, how
// much of it it uses, and the speed along it.
struct SourceTiming
{
	SourceTiming() : start( 0 ), length( 0 ), frame( 0 ), reversed( false ), blend( false ), flow( false ) {}

	TimeMap map;
	// where the clip starts in the file, and how much of it it uses
	double start, length;
	// the duration of a picture of the project
	double frame;
	// the clip goes through the file from its end to its start
	bool reversed;
	// a picture of a clip which goes slower than its file is a mix of the two pictures of the file around its moment
	bool blend;
	// the mix follows the optical flow between the two pictures
	bool flow;

	// What a picture of the project covers of the file, the one which comes at the time p of the file,
	// as the file is read forward or backward.
	double slotWidth( double p, bool sourceForward ) const;
};

#endif // TIMEMAP_H
