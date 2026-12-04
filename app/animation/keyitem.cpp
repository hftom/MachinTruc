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
	
	marked = false;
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



void KeyItem::setMarked( bool b )
{
	if ( marked == b )
		return;
	marked = b;
	update();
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
	QString type;
	switch ( keyType ) {
		case AnimationKey::CONSTANT: type = tr( "Constant" ); break;
		case AnimationKey::LINEAR: type = tr( "Linear" ); break;
		case AnimationKey::EASEIN: type = tr( "Ease in" ); break;
		case AnimationKey::EASEOUT: type = tr( "Ease out" ); break;
		default: type = tr( "Ease in/out" );
	}
	if ( anim->keyIsEnd( this ) )
		return type + "\n" + tr( "Drag: value. Double-click: interpolation." );
	return type + "\n" + tr( "Drag: value. Ctrl: time. Shift: both." ) + "\n" + tr( "Right-click or Delete: delete. Double-click: interpolation. Ctrl+Left/Right: previous/next key." ) + "\n" + tr( "Ctrl+click or Shift+click: select. A selection moves, is copied and deleted together." );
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



QColor KeyItem::typeColor( int type ) // static
{
	switch ( type ) {
		case AnimationKey::LINEAR: return QColor("green");
		case AnimationKey::CURVE: return QColor("red");
		case AnimationKey::EASEIN: return QColor(200, 140, 0);
		case AnimationKey::EASEOUT: return QColor(140, 0, 200);
		default: return QColor("blue");
	}
}



void KeyItem::drawShape( QPainter *painter, int type, const QRectF &r ) // static
{
	if ( type == AnimationKey::CONSTANT )
		painter->drawRect( r );
	else if ( type == AnimationKey::LINEAR ) {
		QPointF c = r.center();
		QPolygonF diamond;
		diamond << QPointF( c.x(), r.top() ) << QPointF( r.right(), c.y() )
				<< QPointF( c.x(), r.bottom() ) << QPointF( r.left(), c.y() );
		painter->drawPolygon( diamond );
	}
	else if ( type == AnimationKey::EASEIN ) {
		// the flat side is on the slow side: left for a slow start
		QPolygonF triangle;
		triangle << r.topLeft() << QPointF( r.right(), r.center().y() ) << r.bottomLeft();
		painter->drawPolygon( triangle );
	}
	else if ( type == AnimationKey::EASEOUT ) {
		QPolygonF triangle;
		triangle << r.topRight() << QPointF( r.left(), r.center().y() ) << r.bottomRight();
		painter->drawPolygon( triangle );
	}
	else
		painter->drawEllipse( r );
}



void KeyItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget )
{
	Q_UNUSED( option );
	Q_UNUSED( widget );
	painter->setPen( pen() );
	painter->setBrush( brush() );
	if ( marked ) {
		// a halo around the keys of the selection
		painter->save();
		painter->setPen( QPen( QColor(255, 140, 0), 2 ) );
		painter->setBrush( QColor(255, 170, 0, 90) );
		painter->drawEllipse( rect().adjusted( -3, -3, 3, 3 ) );
		painter->restore();
	}
	drawShape( painter, keyType, rect() );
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

	anim->keyDragStarted( this, event->modifiers() );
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
	// Ctrl or Shift and a click without a drag: the key joins the selection or leaves it
	if ( firstMove && ( event->modifiers() & ( Qt::ControlModifier | Qt::ShiftModifier ) ) )
		anim->toggleMark( this );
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
