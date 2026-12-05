#include <QPainter>
#include <QDebug>
#include <QCursor>

#include "timeline.h"
#include "typeitem.h"
#include "cursorviewitem.h"



// pixels on each side of the position where the playhead can be grabbed
#define GRAB 5.0
#define HANDLEWIDTH 6.0
#define HANDLEHEIGHT 9.0
// narrower pictures are not tinted
#define MINFRAMEWIDTH 4.0



CursorViewItem::CursorViewItem()
	: activeTrack( 0 ),
	frameWidth( 0 ),
	handleTop( 0 ),
	isMoving( false )
{
	setData( DATAITEMTYPE, TYPECURSOR );
	// the part which can be grabbed, the position being at 0
	setRect( -GRAB, 0, 2 * GRAB + 1, trackHeight() - 2 );
	setPen( Qt::NoPen );
	setAcceptHoverEvents(true);
}



QRectF CursorViewItem::boundingRect() const
{
	// with the handle and the tint of the picture
	return rect().adjusted( GRAB - HANDLEWIDTH - 1, 0, qMax( 0.0, qMax( frameWidth, HANDLEWIDTH + 1 ) - GRAB - 1 ), 0 );
}



void CursorViewItem::setActiveTrack( int t )
{
	activeTrack = qMax(t, 0);
	if ( scene() )
		emit ((Timeline*)scene())->tracksShownChanged();
}



void CursorViewItem::setHeight( double h )
{
	QRectF r = rect();
	r.setHeight( h );
	setRect( r );
	update();
}



void CursorViewItem::setFrameWidth( double w )
{
	if ( w == frameWidth )
		return;
	prepareGeometryChange();
	frameWidth = w;
	update();
}



void CursorViewItem::setHandleTop( double y )
{
	handleTop = y;
	update();
}



void CursorViewItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget )
{
	Q_UNUSED( option );
	Q_UNUSED( widget );

	const QColor red( 255, 45, 45 );
	double h = rect().height();
	painter->save();
	if ( frameWidth >= MINFRAMEWIDTH )
		painter->fillRect( QRectF( 0, 0, frameWidth, h ), QColor( 255, 45, 45, 45 ) );
	painter->fillRect( QRectF( -1, 0, 2, h ), red );

	painter->setRenderHint( QPainter::Antialiasing );
	painter->setPen( Qt::NoPen );
	painter->setBrush( red );
	painter->drawPolygon( QPolygonF() << QPointF( -HANDLEWIDTH, handleTop ) << QPointF( HANDLEWIDTH, handleTop )
		<< QPointF( 0, handleTop + HANDLEHEIGHT ) );
	painter->restore();
}



void CursorViewItem::mousePressEvent( QGraphicsSceneMouseEvent *event )
{
	if ( event->buttons() & Qt::RightButton ) {
		((Timeline*)scene())->chooseTrack( event->scenePos() );
		return;
	}
	startMoveOffset = event->scenePos().x() - x();
}



void CursorViewItem::mouseMoveEvent( QGraphicsSceneMouseEvent *event )
{
	if ( event->buttons() & Qt::RightButton ) {
		return;
	}
	isMoving = true;
	Timeline *t = (Timeline*)scene();
	t->playheadMoved( event->scenePos().x() - startMoveOffset );
}



void CursorViewItem::mouseReleaseEvent( QGraphicsSceneMouseEvent *event )
{
	isMoving = false;
	Timeline *t = (Timeline*)scene();
	t->playheadMoved( event->scenePos().x() - startMoveOffset );
}



void CursorViewItem::hoverMoveEvent( QGraphicsSceneHoverEvent *event )
{
	Q_UNUSED(event);
	setCursor( QCursor(Qt::SizeHorCursor) );
}
