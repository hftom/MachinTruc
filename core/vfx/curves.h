#ifndef CURVES_H
#define CURVES_H

#include <algorithm>

#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>



// A tone curve through control points in [0,1]x[0,1], sorted by x.
// Monotone cubic interpolation (Fritsch-Carlson): the curve never overshoots
// its points, and is flat before the first and after the last one.
class Curve
{
public:
	Curve() { points << QPointF( 0, 0 ) << QPointF( 1, 1 ); }

	QVector<QPointF> points;

	double valueAt( double x ) const {
		int n = points.count();
		if ( x <= points[0].x() )
			return points[0].y();
		if ( x >= points[n - 1].x() )
			return points[n - 1].y();
		int i = 0;
		while ( x > points[i + 1].x() )
			++i;
		double h = points[i + 1].x() - points[i].x();
		double t = (x - points[i].x()) / h;
		double t2 = t * t, t3 = t2 * t;
		double v = (2 * t3 - 3 * t2 + 1) * points[i].y() + (t3 - 2 * t2 + t) * h * tangent( i )
			+ (-2 * t3 + 3 * t2) * points[i + 1].y() + (t3 - t2) * h * tangent( i + 1 );
		return qBound( 0.0, v, 1.0 );
	}

private:
	double slope( int i ) const {
		return (points[i + 1].y() - points[i].y()) / (points[i + 1].x() - points[i].x());
	}

	double tangent( int i ) const {
		int n = points.count();
		if ( i == 0 )
			return slope( 0 );
		if ( i == n - 1 )
			return slope( n - 2 );
		double a = slope( i - 1 ), b = slope( i );
		if ( a * b <= 0 )
			return 0;
		// weighted harmonic mean
		double h0 = points[i].x() - points[i - 1].x(), h1 = points[i + 1].x() - points[i].x();
		double w0 = 2 * h1 + h0, w1 = h1 + 2 * h0;
		return (w0 + w1) / (w0 / a + w1 / b);
	}
};



// The master curve and one curve per channel, stored as a string in projects:
// "x,y;x,y|...|...|..."
class CurveSet
{
public:
	enum { MASTER, RED, GREEN, BLUE, COUNT };
	// closest distance between two points
	static double minGap() { return 0.004; }

	Curve curves[COUNT];

	// output of a channel: its own curve, then the master curve
	double valueAt( int channel, double x ) const {
		return curves[MASTER].valueAt( curves[channel].valueAt( x ) );
	}

	QString toString() const {
		QStringList list;
		for ( int c = 0; c < COUNT; ++c ) {
			QStringList sl;
			for ( int i = 0; i < curves[c].points.count(); ++i )
				sl << QString::number( curves[c].points[i].x(), 'f', 5 ) + "," + QString::number( curves[c].points[i].y(), 'f', 5 );
			list << sl.join( ";" );
		}
		return list.join( "|" );
	}

	// anything unreadable is left to the identity
	static CurveSet fromString( const QString &s ) {
		CurveSet set;
		QStringList list = s.split( "|" );
		for ( int c = 0; c < COUNT && c < list.count(); ++c ) {
			QVector<QPointF> points;
			foreach ( QString p, list[c].split( ";" ) ) {
				QStringList xy = p.split( "," );
				if ( xy.count() != 2 )
					continue;
				QPointF point( qBound( 0.0, xy[0].toDouble(), 1.0 ), qBound( 0.0, xy[1].toDouble(), 1.0 ) );
				if ( points.isEmpty() || point.x() >= points.last().x() + minGap() / 2 )
					points << point;
			}
			if ( points.count() >= 2 )
				set.curves[c].points = points;
		}
		return set;
	}
};

#endif //CURVES_H
