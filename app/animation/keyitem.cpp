#include <QGraphicsScene>
#include <QGraphicsView>

#include "animitem.h"



KeyItem::KeyItem( AnimItem *parent ) : QGraphicsRectItem( parent ),
	keyType( AnimationKey::LINEAR ),
	anim( parent )
{
	setRect( 0, 0, HALFKEYSIZE * 2, HALFKEYSIZE * 2 );
	setAcceptHoverEvents( true );
	setCursor( Qt::SizeVerCursor );

	normalPen.setColor( QColor("black") );
	selectionPen.setColor( QColor("magenta") );
	normalBrush.setStyle( Qt::SolidPattern );
	normalBrush.setColor( Qt::transparent );
	selectionBrush.setStyle( Qt::SolidPattern );
	selectionBrush.setColor( QColor(255, 0, 255, 64 ) );
	
	setSelected( false );
}



void KeyItem::setSelected( bool b )
{
	selected = b;
	if ( selected ) {
		setPen( selectionPen );
		setBrush( selectionBrush );
	}
	else {
		setPen( normalPen );
		setBrush( normalBrush );
	}
}



void KeyItem::setKeyType( int type )
{
	keyType = type;
	update();
}



// The pointer shows what a drag does: value only by default, time only with Ctrl, both with Shift
// (the first and last keys can't move in time).
void KeyItem::updateCursor( Qt::KeyboardModifiers modifiers, bool dragging )
{
	Qt::CursorShape shape = Qt::SizeVerCursor;
	if ( !anim->keyIsEnd( this ) ) {
		if ( modifiers & Qt::ShiftModifier )
			shape = Qt::SizeAllCursor;
		else if ( modifiers & Qt::ControlModifier )
			shape = Qt::SizeHorCursor;
	}
	setCursor( shape );

	// during a drag the item isn't under the pointer any more: set it on the views
	if ( dragging && scene() ) {
		foreach ( QGraphicsView *view, scene()->views() )
			view->viewport()->setCursor( shape );
	}
}



QString KeyItem::toolTipText()
{
	QString type = keyType == AnimationKey::CONSTANT ? tr( "Constant" )
			: keyType == AnimationKey::LINEAR ? tr( "Linear" ) : tr( "Curve" );
	if ( anim->keyIsEnd( this ) )
		return type + "\n" + tr( "Drag: value. Double-click: interpolation." );
	return type + "\n" + tr( "Drag: value. Ctrl: time. Shift: both." ) + "\n" + tr( "Right-click: delete. Double-click: interpolation." );
}



void KeyItem::hoverEnterEvent( QGraphicsSceneHoverEvent *event )
{
	setToolTip( toolTipText() );
	updateCursor( event->modifiers(), false );
}



void KeyItem::hoverMoveEvent( QGraphicsSceneHoverEvent *event )
{
	updateCursor( event->modifiers(), false );
}



void KeyItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget )
{
	if ( keyType == AnimationKey::CONSTANT ) {
		QGraphicsRectItem::paint( painter, option, widget );
		return;
	}

	painter->setPen( pen() );
	painter->setBrush( brush() );
	QRectF r = rect();
	if ( keyType == AnimationKey::LINEAR ) {
		QPointF c = r.center();
		QPolygonF diamond;
		diamond << QPointF( c.x(), r.top() ) << QPointF( r.right(), c.y() )
				<< QPointF( c.x(), r.bottom() ) << QPointF( r.left(), c.y() );
		painter->drawPolygon( diamond );
	}
	else
		painter->drawEllipse( r );
}



void KeyItem::mousePressEvent( QGraphicsSceneMouseEvent *event )
{
	if ( event->button() == Qt::RightButton ) {
		anim->keyDeleteRequested( this );
		event->ignore(); // not a drag: don't grab the mouse
		return;
	}
	if ( event->button() != Qt::LeftButton ) {
		event->ignore();
		return;
	}

	anim->keyDragStarted( this );
	firstMove = true;
	moveStartPosition = scenePos();
	moveStartMouse = event->scenePos();
	anim->itemSelected( this );
	// with Ctrl or Shift the key is going to be dragged in time: the cursor stays as the reference it snaps to
	if ( !( event->modifiers() & ( Qt::ControlModifier | Qt::ShiftModifier ) ) )
		anim->seekToKey( this );
}



void KeyItem::mouseMoveEvent( QGraphicsSceneMouseEvent *event )
{
	updateCursor( event->modifiers(), true );

	if ( firstMove && (event->scenePos() - moveStartMouse).manhattanLength() < SNAPWIDTH )
		return;
	firstMove = false;

	// by default only the value changes, with Ctrl only the time, with Shift both
	QPointF mouse = event->scenePos();
	if ( !( event->modifiers() & Qt::ShiftModifier ) ) {
		if ( event->modifiers() & Qt::ControlModifier )
			mouse.setY( moveStartMouse.y() );
		else
			mouse.setX( moveStartMouse.x() );
	}
	anim->itemMove( this, mouse, moveStartPosition, moveStartMouse );
}



void KeyItem::mouseReleaseEvent( QGraphicsSceneMouseEvent *event )
{
	Q_UNUSED( event );
	if ( scene() ) {
		foreach ( QGraphicsView *view, scene()->views() )
			view->viewport()->unsetCursor();
	}
	anim->keyReleased();
}



void KeyItem::mouseDoubleClickEvent( QGraphicsSceneMouseEvent *event )
{
	Q_UNUSED( event );
	
	anim->keyDoubleClicked( this );
}
