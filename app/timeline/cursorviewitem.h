#ifndef CURSORVIEWITEM_H
#define CURSORVIEWITEM_H

#include <QGraphicsRectItem>
#include <QGraphicsSceneMouseEvent>



// The playhead: a line at its exact position, with a handle on the ruler. It
// also holds the active track.
class CursorViewItem : public QGraphicsRectItem
{
public:
	CursorViewItem();

	virtual void paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget );
	virtual QRectF boundingRect() const;
	void setActiveTrack( int t );
	int getActiveTrack() { return activeTrack; }
	void setHeight( double h );
	// pixels taken by the picture shown, tinted when wide enough
	void setFrameWidth( double w );
	// where the handle is: the top of the ruler
	void setHandleTop( double y );
	bool cursorIsMoving() { return isMoving;}
	
protected:
	void mousePressEvent( QGraphicsSceneMouseEvent *event );
	void mouseMoveEvent( QGraphicsSceneMouseEvent *event );
	void mouseReleaseEvent( QGraphicsSceneMouseEvent *event );
	void hoverMoveEvent( QGraphicsSceneHoverEvent *event );
	
private:
	double startMoveOffset;
	int activeTrack;
	double frameWidth;
	double handleTop;
	bool isMoving;
};

#endif // CURSORVIEWITEM_H
