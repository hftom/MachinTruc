#include <cmath>

#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <QTime>

#include "engine/profile.h"
#include "timeline.h"
#include "typeitem.h"
#include "gui/hintbar.h"
#include "rulerviewitem.h"

#define NTICKS 5
// pixels between two ticks, at least
#define TICKSPACE 18.0
#define ZONESTRIP 5



RulerViewItem::RulerViewItem()
	: frameDuration( 40000 ),
	ticklen( 1 ),
	tickdistance( TICKSPACE ),
	inFrames( false ),
	zoneLeft( 0 ),
	zoneRight( 0 ),
	zoneStartSet( false ),
	zoneEndSet( false )
{
	setData( DATAITEMTYPE, TYPERULER );
	setRect( 0, 0, 1, RULERHEIGHT );
	// the ruler is as long as the timeline: only what is seen is drawn
	setFlag( ItemUsesExtendedStyleOption );
	setAcceptHoverEvents( true );

	int fontSize = 12;
	font = QFont( "Arial", fontSize );
	while ( fontSize > 1 && QFontMetrics( font ).boundingRect( "99:99:99" ).height() > 14 )
		font = QFont( "Arial", --fontSize );
	textWidth = QFontMetrics( font ).boundingRect( "99:99:99.99" ).width();
}



void RulerViewItem::setTimeScale( double pps )
{
	inFrames = false;
	double target = TICKSPACE;
	do {
		ticklen = target / pps;
		tickdistance = pps * ticklen;
		target += 1;
	} while ( tickdistance < TICKSPACE && ticklen > 0 );

	if ( ticklen < 1 ) {
		inFrames = true;
		double ppf = frameDuration * pps / MICROSECOND;
		target = TICKSPACE;
		do {
			ticklen = target / ppf;
			tickdistance = ppf * ticklen;
			target += 1;
		} while ( tickdistance < TICKSPACE && ticklen > 0 );
		if ( ticklen < 1 ) {
			ticklen = 1;
			tickdistance = ppf;
		}
	}
	update();
}



void RulerViewItem::setZone( double left, double right, bool startSet, bool endSet )
{
	zoneLeft = left;
	zoneRight = right;
	zoneStartSet = startSet;
	zoneEndSet = endSet;
	update();
}



QRectF RulerViewItem::zoneRect() const
{
	if ( zoneRight <= zoneLeft )
		return QRectF();
	return QRectF( zoneLeft, 0, zoneRight - zoneLeft, rect().height() );
}



QString RulerViewItem::tickText( qint64 tick ) const
{
	double seconds = (double)tick * ticklen;
	if ( inFrames )
		seconds *= frameDuration / MICROSECOND;
	QTime time = QTime( 0, 0 ).addMSecs( seconds * 1000 );
	if ( !inFrames )
		return time.toString( "hh:mm:ss" );
	return QString( "%1.%2" ).arg( time.toString( "hh:mm:ss" ) )
		.arg( (int)(time.msec() / (frameDuration / MILLISECOND) + 0.5), 2, 10, QChar('0') );
}



void RulerViewItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget )
{
	Q_UNUSED( widget );

	QRectF r = rect();
	QRectF seen = option->exposedRect.intersected( r );
	if ( seen.isEmpty() )
		return;

	painter->save();
	painter->setRenderHint( QPainter::Antialiasing, false );
	QLinearGradient grad( QPointF(0, 0), QPointF(0, r.height()) );
	grad.setColorAt( 0, "#454545" );
	grad.setColorAt( 1, "#2b2b2b" );
	painter->fillRect( QRectF( seen.left(), 0, seen.width(), r.height() ), grad );

	QRectF zone = zoneRect();
	if ( !zone.isEmpty() ) {
		painter->fillRect( zone, QColor( 40, 120, 255, 70 ) );
		painter->fillRect( QRectF( zone.left(), r.height() - ZONESTRIP, zone.width(), ZONESTRIP ), QColor( 40, 130, 255 ) );
	}

	// from the last time written before what is seen, for its end to be drawn
	qint64 tick = qMax( 0.0, floor( (seen.left() - textWidth - 4) / tickdistance ) );
	tick -= tick % NTICKS;
	painter->setFont( font );
	for ( ; tick * tickdistance <= seen.right(); ++tick ) {
		double x = floor( tick * tickdistance );
		if ( tick % NTICKS ) {
			painter->fillRect( QRectF( x, r.height() - 4, 1, 4 ), QColor( "#808080" ) );
			continue;
		}
		painter->fillRect( QRectF( x, 0, 1, r.height() ), QColor( "#808080" ) );
		painter->setPen( QColor( "#d8d8d8" ) );
		painter->drawText( QRectF( x + 4, 0, textWidth + 4, r.height() ), Qt::AlignTop | Qt::AlignLeft, tickText( tick ) );
	}

	if ( !zone.isEmpty() ) {
		QColor line( 150, 200, 255 );
		if ( zoneStartSet )
			painter->fillRect( QRectF( zone.left(), 0, 2, r.height() ), line );
		if ( zoneEndSet )
			painter->fillRect( QRectF( zone.right() - 2, 0, 2, r.height() ), line );
	}
	painter->restore();
}



void RulerViewItem::mousePressEvent( QGraphicsSceneMouseEvent *event )
{
	if ( event->button() == Qt::LeftButton )
		((Timeline*)scene())->trackPressed( event->scenePos() );
}



void RulerViewItem::mouseMoveEvent( QGraphicsSceneMouseEvent *event )
{
	if ( event->buttons() & Qt::LeftButton )
		((Timeline*)scene())->trackPressed( QPointF( qMax( event->scenePos().x(), 0.0 ), event->scenePos().y() ) );
}



void RulerViewItem::hoverMoveEvent( QGraphicsSceneHoverEvent *event )
{
	Q_UNUSED( event );
	((Timeline*)scene())->hover( HintBar::RULER );
}



void RulerViewItem::hoverLeaveEvent( QGraphicsSceneHoverEvent *event )
{
	Q_UNUSED( event );
	((Timeline*)scene())->hover( HintBar::NONE );
}
