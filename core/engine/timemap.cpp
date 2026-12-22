#include <math.h>

#include <QtGlobal>

#include "engine/timemap.h"



const double TimeMap::MINSPEED = 0.01;



void TimeMap::setConstant( double speed )
{
	constant = speed;
	keys.clear();
}



void TimeMap::setKeys( const QList<Key> &list )
{
	if ( list.count() < 2 ) {
		setConstant( list.isEmpty() ? 1.0 : qMax( MINSPEED, list.first().speed ) );
		return;
	}
	keys = list;
	for ( int i = 0; i < keys.count(); ++i ) {
		keys[i].speed = qMax( MINSPEED, keys[i].speed );
		// in order, and apart: a step would be a division by zero
		if ( i > 0 )
			keys[i].time = qMax( keys[i].time, keys[i - 1].time + 1.0 );
	}
	keys[0].time = 0;
}



bool TimeMap::operator==( const TimeMap &other ) const
{
	if ( isConstant() != other.isConstant() )
		return false;
	if ( isConstant() )
		return constant == other.constant;
	if ( keys.count() != other.keys.count() )
		return false;
	for ( int i = 0; i < keys.count(); ++i ) {
		if ( keys[i].time != other.keys[i].time || keys[i].speed != other.keys[i].speed )
			return false;
	}
	return true;
}



double TimeMap::speedAt( double t ) const
{
	if ( isConstant() )
		return constant;
	if ( t <= 0 )
		return keys.first().speed;
	for ( int i = 1; i < keys.count(); ++i ) {
		if ( t < keys[i].time ) {
			const Key &a = keys[i - 1], &b = keys[i];
			return a.speed + (b.speed - a.speed) * (t - a.time) / (b.time - a.time);
		}
	}
	return keys.last().speed;
}



double TimeMap::used( double t ) const
{
	if ( t <= 0 )
		return t * keys.first().speed;
	double total = 0;
	for ( int i = 1; i < keys.count(); ++i ) {
		const Key &a = keys[i - 1], &b = keys[i];
		if ( t >= b.time ) {
			total += (a.speed + b.speed) / 2.0 * (b.time - a.time);
			continue;
		}
		double x = t - a.time;
		double slope = (b.speed - a.speed) / (b.time - a.time);
		return total + a.speed * x + slope * x * x / 2.0;
	}
	return total + keys.last().speed * (t - keys.last().time);
}



double TimeMap::span( double t0, double t1 ) const
{
	if ( isConstant() )
		return (t1 - t0) * constant;
	return used( t1 ) - used( t0 );
}



double TimeMap::timeOfSpan( double s ) const
{
	if ( isConstant() )
		return s / constant;
	if ( s <= 0 )
		return s / keys.first().speed;
	double total = 0;
	for ( int i = 1; i < keys.count(); ++i ) {
		const Key &a = keys[i - 1], &b = keys[i];
		double part = (a.speed + b.speed) / 2.0 * (b.time - a.time);
		if ( s >= total + part ) {
			total += part;
			continue;
		}
		double slope = (b.speed - a.speed) / (b.time - a.time);
		double rest = s - total;
		// slope * x^2 / 2 + a.speed * x = rest, the root which does not take the difference of two close numbers
		double x = 2.0 * rest / (a.speed + sqrt( a.speed * a.speed + 2.0 * slope * rest ));
		return a.time + x;
	}
	return keys.last().time + (s - total) / keys.last().speed;
}



void TimeMap::trimHead( double d )
{
	if ( isConstant() || d == 0 )
		return;
	if ( d < 0 ) {
		// the first speed goes on over what is added
		for ( int i = 0; i < keys.count(); ++i )
			keys[i].time -= d;
		keys.prepend( Key( 0, keys.first().speed ) );
		return;
	}
	Key first( 0, speedAt( d ) );
	QList<Key> rest;
	for ( int i = 0; i < keys.count(); ++i ) {
		if ( keys[i].time - d > 0 )
			rest << Key( keys[i].time - d, keys[i].speed );
	}
	if ( rest.isEmpty() ) {
		setConstant( first.speed );
		return;
	}
	keys = QList<Key>() << first << rest;
}



double SourceTiming::slotWidth( double p, bool sourceForward ) const
{
	// the time of the clip at p
	double t = map.timeOfSpan( reversed ? start + length - p : p - start );
	// the clip goes on in the same direction as the file does, unless it is reversed
	bool clipForward = sourceForward != reversed;
	return clipForward ? map.span( t, t + frame ) : map.span( t - frame, t );
}
