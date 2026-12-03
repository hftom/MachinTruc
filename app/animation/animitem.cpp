#include <math.h>

#include <QPainter>
#include <QDebug>

#include "engine/util.h"
#include "animitem.h"

#define BORDER 5



AnimItem::AnimItem() : QGraphicsRectItem(),
	currentParamWidget( NULL ),
	currentFilterWidget( NULL ),
	lastPts( 0 ),
	draggingCursor( false ),
	cursorPos( -1 )
{
	setToolTip( tr( "Click or drag to move the cursor, double-click to add a key,\nright-click a key to delete it, double-click a key to change its interpolation\n(square: constant, diamond: linear, circle: curve)" ) );
	setRect( 0, 0, 10, 10 );
	setPen( QPen( QColor("silver") ) );
	setBrush( QBrush( QColor(255,255,200) ) );

	reset();
}



void AnimItem::reset()
{
	if ( currentFilterWidget )
		currentFilterWidget->setAnimActive( NULL );

	if ( currentParamWidget )
		disconnect( currentParamWidget, SIGNAL(keyValueChanged(Parameter*,QVariant)), this, SLOT(keyValueChanged(Parameter*,QVariant)) );

	currentParam = NULL;
	currentParamWidget = NULL;
	currentFilterWidget = NULL;
	currentKeyIndex = 0;
	draggingCursor = false;
	cursorPos = -1;
}



void AnimItem::setCursorPos( double pts, bool isPlaying )
{
	Q_UNUSED( isPlaying );

	lastPts = pts;
	updateCursor();
}



void AnimItem::updateCursor()
{
	double pos = -1;
	if ( currentParam && currentFilterWidget ) {
		QSharedPointer<Filter> f = currentFilterWidget->getFilter();
		if ( f && f->getLength() > 0 )
			pos = ( lastPts - ( f->getPosition() + f->getPositionOffset() ) ) / f->getLength();
	}

	if ( qAbs( pos - cursorPos ) > 0.00001 ) {
		cursorPos = pos;
		update();
	}
}



void AnimItem::seekFromX( double x )
{
	if ( !currentFilterWidget || rect().width() <= 0 )
		return;
	QSharedPointer<Filter> f = currentFilterWidget->getFilter();
	if ( !f || f->getLength() <= 0 )
		return;

	double pts = f->getPosition() + f->getPositionOffset() + qBound( 0.0, x / rect().width(), 1.0 ) * f->getLength();
	lastPts = pts;
	updateCursor();
	emit seekTo( pts );
}



void AnimItem::mousePressEvent( QGraphicsSceneMouseEvent *event )
{
	if ( event->button() == Qt::LeftButton && currentParam ) {
		draggingCursor = true;
		seekFromX( event->scenePos().x() );
	}
	else
		event->ignore();
}



void AnimItem::mouseMoveEvent( QGraphicsSceneMouseEvent *event )
{
	if ( draggingCursor )
		seekFromX( event->scenePos().x() );
}



void AnimItem::mouseReleaseEvent( QGraphicsSceneMouseEvent *event )
{
	Q_UNUSED( event );
	draggingCursor = false;
}



// Pushes an undo step if the graph differs from the last one.
void AnimItem::commitEdit( bool mergeable )
{
	if ( !currentParam || !currentFilterWidget )
		return;

	QList<AnimationKey> now = currentParam->graph.keys;
	bool same = ( now.count() == committedKeys.count() );
	for ( int i = 0; same && i < now.count(); ++i )
		same = now[i].keyType == committedKeys[i].keyType && now[i].x == committedKeys[i].x && now[i].y == committedKeys[i].y;
	if ( same )
		return;

	QList<AnimationKey> old = committedKeys;
	committedKeys = now;
	emit animUndoCommand( currentFilterWidget->getFilter(), currentParam, old, now, mergeable );
}



void AnimItem::keyReleased()
{
	commitEdit( false );
}



void AnimItem::removeGraph()
{
	if ( currentParam ) {
		while ( !currentParam->graph.keys.isEmpty() )
			currentParam->graph.keys.takeFirst();
		while ( !keys.isEmpty() )
			delete keys.takeFirst();
		commitEdit( false );

		sendValue( currentParam->getNormalizedKeyValue( currentParam->value.toDouble() ) );
		reset();
	}
}



void AnimItem::sendValue( double val )
{
	if ( currentParamWidget ) {
		currentParamWidget->animValueChanged( currentParam->getUnnormalizedValue( val ) );
		emit updateFrame();
	}
}



void AnimItem::ovdUpdate( QList<OVDUpdateMessage> msg )
{
	if ( !msg.count() )
		return;

	int i;
	for ( i = 0; i < msg.count(); ++i ) {
		OVDUpdateMessage m = msg[i];
		m.filter->ovdUpdate( m.messageType, m.values );
	}

	bool updated = false;
	double updatedValue;
	if ( currentParam && currentParamWidget && currentFilterWidget && currentFilterWidget->getFilter() == msg[0].filter ) {
		for ( i = 0; i < msg.count(); ++i ) {
			OVDUpdateMessage m = msg[i];
			if ( m.messageType == "translate" ) {
				if ( currentParam->id == "xOffset" ) {
					currentParamWidget->animValueChanged( updatedValue = m.values.x() );
					updated = true;
					break;
				}
				else if ( currentParam->id == "yOffset" ) {
					currentParamWidget->animValueChanged( updatedValue = m.values.y() );
					updated = true;
					break;
				}
			}
			else if ( m.messageType == "scale" && currentParam->id == "sizePercent" ) {
				currentParamWidget->animValueChanged( updatedValue = m.values.x() );
				updated = true;
				break;
			}
		}
	}

	emit ovdValueChanged( currentParamWidget );
	if ( updated ) {
		keyValueChanged( currentParam, updatedValue * 100.0 );
	}
	else
		emit updateFrame();
}



void AnimItem::keyValueChanged( Parameter *p, QVariant val )
{
	double value;

	switch ( p->type ) {
		case Parameter::PDOUBLE:
		case Parameter::PINPUTDOUBLE:
			value = val.toDouble() / 100.0;
			break;
		case Parameter::PINT:
			value = val.toDouble();
			break;
		default:
			return;
	}

	QRectF r = rect();
	double w = r.width();
	double h = r.height();
	currentParam->graph.keys[currentKeyIndex].y = currentParam->getNormalizedKeyValue( value );
	double x = currentParam->graph.keys[currentKeyIndex].x * w - HALFKEYSIZE;
	double y = h - currentParam->graph.keys[currentKeyIndex].y * h - HALFKEYSIZE + BORDER;
	keys[currentKeyIndex]->setPos( x, y );
	propagateConstant( currentKeyIndex );
	commitEdit( true );
	update();
	emit updateFrame();
}



// Creates the key items from the graph of the current parameter (a flat one if it has none yet).
void AnimItem::buildKeys()
{
	while ( !keys.isEmpty() )
		delete keys.takeFirst();

	QRectF r = rect();
	double w = r.width();
	double h = r.height();

	if ( !currentParam->graph.keys.count() ) {
		double val = currentParam->getNormalizedKeyValue( currentParam->value.toDouble() );
		currentParam->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 0, val ) );
		currentParam->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 1, val ) );
	}

	for ( int i = 0; i < currentParam->graph.keys.count(); ++i ) {
		KeyItem *k = new KeyItem( this );
		k->setKeyType( currentParam->graph.keys[i].keyType );
		double x = currentParam->graph.keys[i].x * w - HALFKEYSIZE;
		double y = h - currentParam->graph.keys[i].y * h - HALFKEYSIZE + BORDER;
		k->setPos( x, y );
		keys.append( k );
	}

	committedKeys = currentParam->graph.keys;
}



// The graph of the parameter was changed from outside (undo/redo): reload the keys.
// Returns false if the editor isn't showing this parameter.
bool AnimItem::refresh( Parameter *p )
{
	if ( !currentParam || currentParam != p )
		return false;

	int index = currentKeyIndex;
	buildKeys();
	itemSelected( keys[qBound( 0, index, keys.count() - 1 )] );
	update();
	emit updateFrame();
	return true;
}



void AnimItem::setCurrentParam( FilterWidget *f, ParameterWidget *pw, Parameter *p )
{
	reset();

	while ( !keys.isEmpty() )
		delete keys.takeFirst();

	if ( !p || !pw || !f ) {
		update();
		return;
	}

	currentParam = p;
	currentParamWidget = pw;
	currentFilterWidget = f;

	buildKeys();
	currentFilterWidget->setAnimActive( currentParam );
	updateCursor();
	itemSelected( keys.first() );
	connect( currentParamWidget, SIGNAL(keyValueChanged(Parameter*,QVariant)), this, SLOT(keyValueChanged(Parameter*,QVariant)) );

	update();
}



bool AnimItem::filterDeleted( Clip *c, QSharedPointer<Filter> f )
{
	Q_UNUSED( c );

	if ( currentFilterWidget && currentFilterWidget->getFilter() == f ) {
		setCurrentParam( NULL, NULL, NULL );
		return true;
	}
	return false;
}



void AnimItem::quitEditor()
{
	reset();
}



void AnimItem::setSize( const QSize &size )
{
	int i;

	double w = size.width();
	double h = size.height() - 2 * BORDER;
	setRect( 0, BORDER, w, h );
	if ( currentParam ) {
		for ( i = 0; i < keys.count(); ++i ) {
			double x = currentParam->graph.keys[i].x * w - HALFKEYSIZE;
			double y = h - currentParam->graph.keys[i].y * h - HALFKEYSIZE + BORDER;
			keys[i]->setPos( x, y );
		}
	}
}



void AnimItem::itemSelected( KeyItem *it )
{
	int i;

	for ( i = 0; i < keys.count(); ++i ) {
		if ( keys[i] == it ) {
			sendValue( currentParam->graph.keys[i].y );
			currentKeyIndex = i;
		}
		keys[i]->setSelected( false );
	}
	it->setSelected( true );
	update();
}



void AnimItem::itemMove( KeyItem *it, QPointF mouse, QPointF startPos, QPointF startMouse )
{
	int index = keys.indexOf( it );

	QPointF newPos = startPos + mouse - startMouse;
	QPointF center = newPos + QPointF( HALFKEYSIZE, HALFKEYSIZE );
	QRectF r = rect();
	r.setBottomRight( r.bottomRight() - QPointF( 1, 1 ) );

	center.ry() = qBound( r.y(), center.y(), r.height() + BORDER );

	if ( index == 0 )
		center.rx() = 0;
	else if ( index == keys.count() - 1 )
		center.rx() = r.width();
	else
		center.rx() = qBound( keys[index-1]->scenePos().x() + HALFKEYSIZE + 1.5,
				center.x(), keys[index+1]->scenePos().x() + HALFKEYSIZE - 1.5 );

	currentParam->graph.keys[index].x = center.x() / r.width();
	currentParam->graph.keys[index].y = 1.0 - (center.y() - BORDER) / r.height();
	it->setPos( center - QPointF( HALFKEYSIZE, HALFKEYSIZE ) );

	propagateConstant( index );
	sendValue( currentParam->graph.keys[index].y );
	update();
}



void AnimItem::mouseDoubleClickEvent( QGraphicsSceneMouseEvent *event )
{
	int i;

	if ( !currentParam )
		return;

	QRectF r = rect();
	r.setBottomRight( r.bottomRight() - QPointF( 1, 1 ) );
	double x = event->scenePos().x() / r.width();
	double y = 1.0 - event->scenePos().y() / r.height();

	for ( i = 0; i < currentParam->graph.keys.count(); ++i ) {
		if ( x < currentParam->graph.keys[i].x ) {
			currentParam->graph.keys.insert( i, AnimationKey( AnimationKey::LINEAR, x, y ) );
			keys.insert( i, new KeyItem( this ) );
			keys[i]->setPos( event->scenePos() - QPointF( HALFKEYSIZE, HALFKEYSIZE ) );
			itemMove( keys[i], QPointF( 0, 0 ), keys[i]->pos(), QPointF( 0, 0 ) );
			itemSelected( keys[i] );
			commitEdit( false );
			break;
		}
	}

	emit updateFrame();
}



void AnimItem::keyDoubleClicked( KeyItem *it )
{
	int index = keys.indexOf( it );

	if ( currentParam->graph.keys[index].keyType == AnimationKey::CONSTANT )
		currentParam->graph.keys[index].keyType = AnimationKey::LINEAR;
	else if ( currentParam->graph.keys[index].keyType == AnimationKey::LINEAR )
		currentParam->graph.keys[index].keyType = AnimationKey::CURVE;
	else {
		currentParam->graph.keys[index].keyType = AnimationKey::CONSTANT;
		propagateConstant( index );
	}
	it->setKeyType( currentParam->graph.keys[index].keyType );
	commitEdit( false );

	update();
	emit updateFrame();
}



void AnimItem::keyDeleteRequested( KeyItem *it )
{
	int index = keys.indexOf( it );

	// the first and last keys are the bounds of the animation
	if ( !currentParam || index < 1 || index > keys.count() - 2 )
		return;

	// the request comes from the key's own mouse event: delete it afterwards
	QMetaObject::invokeMethod( this, "deleteKey", Qt::QueuedConnection, Q_ARG( int, index ) );
}



void AnimItem::deleteKey( int index )
{
	if ( !currentParam || index < 1 || index > keys.count() - 2 )
		return;

	delete keys.takeAt( index );
	currentParam->graph.keys.removeAt( index );

	// a constant key before the deleted one now holds up to the new next key
	propagateConstant( index - 1 );
	itemSelected( keys[index - 1] );
	commitEdit( false );
	update();
	emit updateFrame();
}



void AnimItem::propagateConstant( int index )
{
	int i = index;
	while ( i != keys.count() - 1 && currentParam->graph.keys[i].keyType == AnimationKey::CONSTANT ) {
		currentParam->graph.keys[i+1].y = currentParam->graph.keys[i].y;
		keys[i+1]->setY( keys[i]->y() );
		++i;
	}
	i = index;
	while ( i > 0 && currentParam->graph.keys[i-1].keyType == AnimationKey::CONSTANT ) {
		currentParam->graph.keys[i-1].y = currentParam->graph.keys[i].y;
		keys[i-1]->setY( keys[i]->y() );
		--i;
	}
}



// Quarters of the value range, and a time scale from the start of the effect.
void AnimItem::paintGrid( QPainter *painter, int w, int h )
{
	QPen pen( QColor(225, 225, 165) );
	pen.setStyle( Qt::DotLine );
	painter->setPen( pen );
	for ( int k = 1; k < 4; ++k )
		painter->drawLine( 0, BORDER + h * k / 4, w, BORDER + h * k / 4 );

	QSharedPointer<Filter> f = currentFilterWidget ? currentFilterWidget->getFilter() : QSharedPointer<Filter>();
	if ( !f || f->getLength() <= 0 )
		return;

	// pts are in microseconds
	double seconds = f->getLength() / 1000000.0;
	static const double steps[] = { 0.1, 0.2, 0.5, 1, 2, 5, 10, 30, 60, 120, 300, 600, 1800, 3600 };
	double step = steps[sizeof(steps) / sizeof(steps[0]) - 1];
	for ( unsigned i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i ) {
		if ( steps[i] / seconds * w >= 50 ) {
			step = steps[i];
			break;
		}
	}

	for ( double t = step; t < seconds; t += step ) {
		int x = (int)( t / seconds * w );
		painter->setPen( pen );
		painter->drawLine( x, BORDER, x, BORDER + h );
		painter->setPen( QColor(170, 170, 120) );
		painter->drawText( x + 2, BORDER + h - 2, QString( "%1 s" ).arg( t ) );
	}
}



void AnimItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget )
{
	QGraphicsRectItem::paint( painter, option, widget );

	if ( !currentParam )
		return;

	int i, j, w = rect().width(), h = rect().height();
	QPen pen;
	pen.setWidth( 1 );

	paintGrid( painter, w, h );

	for ( i = 0; i < currentParam->graph.keys.count() - 1; ++i ) {
		int x1 = currentParam->graph.keys[i].x * w;
		int x2 = currentParam->graph.keys[i+1].x * w;
		double y1 = currentParam->graph.keys[i].y;
		double y2 = currentParam->graph.keys[i+1].y;

		double ipol;
		if ( currentParam->graph.keys[i].keyType == AnimationKey::LINEAR ) {
			pen.setColor( QColor("green") );
			painter->setPen( pen );
			ipol = linearInterpolate( y1, y2, 0 );
		}
		else if ( currentParam->graph.keys[i].keyType == AnimationKey::CURVE ) {
			pen.setColor( QColor("red") );
			painter->setPen( pen );
			ipol = cosineInterpolate( y1, y2, 0 );
		}
		else {
			pen.setColor( QColor("blue") );
			painter->setPen( pen );
			ipol = y1;
		}
		int lastX = x1;
		int lastY = h - (ipol * h);
		painter->drawPoint( lastX, lastY );
		for ( j = x1 + 1; j < x2 + 1; ++j ) {
			if ( currentParam->graph.keys[i].keyType == AnimationKey::LINEAR )
				ipol = linearInterpolate( y1, y2, (double)(j - x1) / (double)( x2 - x1 ) );
			else if ( currentParam->graph.keys[i].keyType == AnimationKey::CURVE )
				ipol = cosineInterpolate( y1, y2, (double)(j - x1) / (double)( x2 - x1 ) );
			else
				ipol = y1;
			int y = h - (ipol * h);
			painter->drawLine( lastX, lastY + BORDER, j, y + BORDER );
			lastX = j;
			lastY = y;
		}
	}

	if ( cursorPos >= 0 && cursorPos <= 1 ) {
		pen.setColor( QColor(128, 128, 128) );
		painter->setPen( pen );
		int x = qMin( (int)( cursorPos * w ), w - 1 );
		painter->drawLine( x, BORDER, x, BORDER + h );

		// value of the parameter under the cursor
		double v = currentParam->getUnnormalizedValue( currentParam->graph.valueAt( cursorPos ) );
		QString text = QString::number( v, 'f', currentParam->type == Parameter::PINT ? 0 : 2 ) + currentParam->suffix;

		// time from the start of the effect (pts are in microseconds)
		QSharedPointer<Filter> f = currentFilterWidget->getFilter();
		if ( f )
			text += QString( "  (%1 s)" ).arg( cursorPos * f->getLength() / 1000000.0, 0, 'f', 2 );
		int tw = painter->fontMetrics().horizontalAdvance( text );
		int tx = ( x + 4 + tw < w ) ? x + 4 : x - 4 - tw;
		painter->setPen( QColor(80, 80, 80) );
		painter->drawText( tx, BORDER + painter->fontMetrics().ascent() + 2, text );
	}
}
