#ifndef RULERVIEWITEM_H
#define RULERVIEWITEM_H

#include <QFont>
#include <QGraphicsRectItem>
#include <QGraphicsSceneMouseEvent>



// The ruler over the tracks: the times, the marked zone, and a click or a drag
// moves the playhead. It stays on top of the view when the tracks are scrolled.
class RulerViewItem : public QGraphicsRectItem
{
public:
	RulerViewItem();

	void setTimeScale( double pps );
	void setFrameDuration( double d ) { frameDuration = d; }

	// The marked zone, in pixels, none if right <= left. A line shows each
	// bound which has been set.
	void setZone( double left, double right, bool startSet, bool endSet );
	// from the first to the last pixel of the zone, empty if none
	QRectF zoneRect() const;

	virtual void paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget );

protected:
	void mousePressEvent( QGraphicsSceneMouseEvent *event );
	void mouseMoveEvent( QGraphicsSceneMouseEvent *event );
	void hoverMoveEvent( QGraphicsSceneHoverEvent *event );
	void hoverLeaveEvent( QGraphicsSceneHoverEvent *event );

private:
	// the time written at a tick, ticks being counted from the start
	QString tickText( qint64 tick ) const;

	QFont font;
	double frameDuration;
	// the ticks, one out of NTICKS having its time written, are ticklen
	// seconds or, when zoomed in, frames apart
	int ticklen;
	double tickdistance;
	bool inFrames;
	int textWidth;

	double zoneLeft, zoneRight;
	bool zoneStartSet, zoneEndSet;
};

#endif // RULERVIEWITEM_H
