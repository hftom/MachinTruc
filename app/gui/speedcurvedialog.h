#ifndef SPEEDCURVEDIALOG_H
#define SPEEDCURVEDIALOG_H

#include <QDialog>
#include <QWidget>

#include "engine/timemap.h"

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;



// The speed of a clip along its time, as a curve whose points can be moved with the mouse.
// Time is the one of the clip (µs from its first picture), the speed is the one of the file
// per second of the timeline, drawn on a logarithmic scale.
class SpeedGraph : public QWidget
{
	Q_OBJECT
public:
	explicit SpeedGraph( QWidget *parent = NULL );

	// the length of file which the clip goes through, which the curve has to use up exactly
	void setUsed( double length );
	// at least two points; the first one is at time 0, the last one is moved to the end of the clip
	void setKeys( const QList<TimeMap::Key> &list );
	QList<TimeMap::Key> keyList() const { return keys; }
	// how long the time axis is, and where the clip ends (0: not shown)
	void setAxis( double end, double clipEnd );
	double axis() const { return axisEnd; }
	int current() const { return selected; }
	void select( int index );
	// a point moved by a field and not by the mouse
	void setKey( int index, double time, double speed );
	// a point added on the curve at that time, or taken off
	void addKeyAt( double time );
	bool removeKey( int index );

	// where a point is drawn, and what a pixel of the graph means (the mouse of the tests)
	QPoint keyPosition( int index ) const;
	QSize sizeHint() const;
	QSize minimumSizeHint() const;

	static const double MAXSPEED;

signals:
	void changed();
	void selectionChanged();
	// the mouse let go of a point: the axis can follow the curve
	void released();

protected:
	void paintEvent( QPaintEvent *event );
	void mousePressEvent( QMouseEvent *event );
	void mouseMoveEvent( QMouseEvent *event );
	void mouseReleaseEvent( QMouseEvent *event );
	void mouseDoubleClickEvent( QMouseEvent *event );

private:
	QRectF plot() const;
	QPointF toPixel( const TimeMap::Key &k ) const;
	double timeAt( double x ) const;
	double speedAtPixel( double y ) const;
	int keyAt( const QPointF &p ) const;
	// the time a point can be moved to, between its neighbours
	double limitTime( int index, double time ) const;
	// The last point is where the clip ends: the file is used up there. False if the points before it
	// already use all of it.
	bool solveEnd();
	// the length of file used up to the point `count - 1` of the list
	static double usedBefore( const QList<TimeMap::Key> &list, int count );

	QList<TimeMap::Key> keys;
	int selected;
	bool dragging;
	double axisEnd, clipEnd, used;
};



class SpeedCurveDialog : public QDialog
{
	Q_OBJECT
public:
	// `length` is the length of the clip, `used` the length of its file it goes through and which stays the same
	SpeedCurveDialog( QWidget *parent, const TimeMap &map, double length, double used, bool reversed, bool blend = false, bool flow = false );

	// a constant speed if all the points are at the same one
	TimeMap timeMap() const;
	bool isReversed() const;
	// the pictures of the slow parts are mixed
	bool blends() const;
	// and they are mixed along the motion between them (optical flow), which is only when they are mixed
	bool flows() const;
	// the length of the clip with this curve, for the same part of the file
	double newLength() const;

protected:
	// Return in a field of the point validates the number, and does not press OK
	bool eventFilter( QObject *object, QEvent *event );

private slots:
	void curveChanged();
	void selectionChanged();
	void pointEdited();
	void removePoint();
	void addPoint();
	void setConstantSpeed( double s );
	void followCurve();

private:
	void showLength();
	SpeedGraph *graph;
	QDoubleSpinBox *timeBox, *speedBox, *allBox;
	QPushButton *addButton, *removeButton;
	QCheckBox *reverse, *blend, *flow;
	QLabel *lengthLabel;
	double clipLength, usedLength;
	// the curve as it was given, to return it when nothing was changed
	QList<TimeMap::Key> initialKeys;
	TimeMap original;
	bool settingFields;
};

#endif // SPEEDCURVEDIALOG_H
