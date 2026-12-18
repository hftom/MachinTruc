#ifndef TIMELINEOVERVIEW_H
#define TIMELINEOVERVIEW_H

#include <QWidget>

#define OVERVIEWHEIGHT 40



class QGraphicsView;
class Timeline;



// The whole timeline under the tracks, with a frame around the part shown. It
// scrolls and zooms the view, in place of a scroll bar; the playhead stays.
class TimelineOverview : public QWidget
{
public:
	TimelineOverview( Timeline *t, QGraphicsView *v, QWidget *parent = 0 );

	// the frame around the part shown, never too narrow to be grabbed
	QRectF frameRect() const;

protected:
	void paintEvent( QPaintEvent *event );
	void mousePressEvent( QMouseEvent *event );
	void mouseMoveEvent( QMouseEvent *event );
	void mouseReleaseEvent( QMouseEvent *event );
	void wheelEvent( QWheelEvent *event );
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	void enterEvent( QEnterEvent *event );
#else
	void enterEvent( QEvent *event );
#endif
	void leaveEvent( QEvent *event );

private:
	enum Part{ NOTHING, INSIDE, LEFTSIDE, RIGHTSIDE };

	Part partAt( double x ) const;
	// what the strip holds, in time
	double span() const;
	// the part shown by the view, in time
	double shownStart() const;
	double shownDuration() const;
	void showFrom( double time );

	Timeline *timeline;
	QGraphicsView *view;

	// the gesture going on
	Part dragged;
	double pressX, pressStart;
	// the span when it began: it must not move under the mouse
	double pressSpan;
	// of the side not dragged, while zooming
	double fixedTime;
	// from the mouse to the side dragged
	double sideOffset;
};

#endif // TIMELINEOVERVIEW_H
