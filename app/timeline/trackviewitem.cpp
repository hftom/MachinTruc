#include <QPainter>

#include "timeline.h"
#include "typeitem.h"
#include "trackviewitem.h"
#include "gui/hintbar.h"



TrackViewItem::TrackViewItem()
{
	setData( DATAITEMTYPE, TYPETRACK );
	setAcceptHoverEvents( true );
	setRect( 0, 0, 1, trackHeight() );
	
	QLinearGradient grad( QPointF(0, 0), QPointF(0, 1) );
	grad.setCoordinateMode( QGradient::ObjectBoundingMode );
	// dark, the clips are what is to be seen
	grad.setColorAt( 0, "#2c2f36" );
	grad.setColorAt( 1, "#23262c" );

	setPen( QColor( "#23262c" ) );
	setBrush( QBrush( grad ) );
}



void TrackViewItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget )
{
	QGraphicsRectItem::paint( painter, option, widget );
	
	QRectF r = rect();
	painter->setPen( QColor( 0, 0, 0, 160 ) );
	painter->drawLine( r.topLeft(), r.topRight() );
}



void TrackViewItem::mousePressEvent( QGraphicsSceneMouseEvent * event )
{
	Timeline *t = (Timeline*)scene();
	if (event->modifiers() & Qt::ShiftModifier) {
		t->trackSelectWindow( event->scenePos() );
	}
	else if ( event->button() == Qt::LeftButton ) {
		if (event->modifiers() & Qt::ControlModifier) {
			t->startMoveTimeline();
		}
		else {
			t->trackPressed( event->scenePos() );
		}
	}
	else if ( event->button() == Qt::RightButton ) {
		t->trackPressedRightBtn( this, event->screenPos() );
	}
}



void TrackViewItem::mouseMoveEvent( QGraphicsSceneMouseEvent *event )
{
	Timeline *t = (Timeline*)scene();
	if (event->modifiers() & Qt::ShiftModifier) {
		t->trackSelectWindowMove( event->scenePos() );
	}
}



void TrackViewItem::mouseReleaseEvent( QGraphicsSceneMouseEvent *event )
{
	Timeline *t = (Timeline*)scene();
	t->trackSelectWindowRelease(event->modifiers() & Qt::ControlModifier);
}



// on the empty part of the track: over a clip, the clip gets the moves
void TrackViewItem::hoverMoveEvent( QGraphicsSceneHoverEvent *event )
{
	Q_UNUSED( event );
	((Timeline*)scene())->hover( HintBar::TRACK );
}



void TrackViewItem::hoverLeaveEvent( QGraphicsSceneHoverEvent *event )
{
	Q_UNUSED( event );
	((Timeline*)scene())->hover( HintBar::NONE );
}
