#ifndef MUTEICONS_H
#define MUTEICONS_H

#include <QPainter>
#include <QPainterPath>



// The small pictures of the sound and of the picture, drawn in a square: crossed out when they are cut.
namespace MuteIcons
{

inline void speaker( QPainter *painter, const QRectF &r, bool off, const QColor &color )
{
	painter->save();
	painter->setRenderHint( QPainter::Antialiasing );
	double u = qMin( r.width(), r.height() );
	QPointF c = r.center();
	QPainterPath body;
	body.moveTo( c.x() - u * 0.40, c.y() - u * 0.16 );
	body.lineTo( c.x() - u * 0.20, c.y() - u * 0.16 );
	body.lineTo( c.x() + u * 0.06, c.y() - u * 0.38 );
	body.lineTo( c.x() + u * 0.06, c.y() + u * 0.38 );
	body.lineTo( c.x() - u * 0.20, c.y() + u * 0.16 );
	body.lineTo( c.x() - u * 0.40, c.y() + u * 0.16 );
	body.closeSubpath();
	painter->setPen( Qt::NoPen );
	painter->setBrush( color );
	painter->drawPath( body );
	if ( !off ) {
		painter->setBrush( Qt::NoBrush );
		painter->setPen( QPen( color, qMax( 1.0, u / 11.0 ) ) );
		painter->drawArc( QRectF( c.x() - u * 0.10, c.y() - u * 0.20, u * 0.40, u * 0.40 ), -50 * 16, 100 * 16 );
		painter->drawArc( QRectF( c.x() - u * 0.20, c.y() - u * 0.34, u * 0.60, u * 0.68 ), -50 * 16, 100 * 16 );
	}
	painter->restore();
}



inline void eye( QPainter *painter, const QRectF &r, const QColor &color )
{
	painter->save();
	painter->setRenderHint( QPainter::Antialiasing );
	double u = qMin( r.width(), r.height() );
	QPointF c = r.center();
	QPainterPath lid;
	lid.moveTo( c.x() - u * 0.44, c.y() );
	lid.quadTo( c.x(), c.y() - u * 0.62, c.x() + u * 0.44, c.y() );
	lid.quadTo( c.x(), c.y() + u * 0.62, c.x() - u * 0.44, c.y() );
	painter->setPen( QPen( color, qMax( 1.0, u / 11.0 ) ) );
	painter->setBrush( Qt::NoBrush );
	painter->drawPath( lid );
	painter->setPen( Qt::NoPen );
	painter->setBrush( color );
	painter->drawEllipse( c, u * 0.12, u * 0.12 );
	painter->restore();
}



// the red stroke over an icon of what is cut
inline void cut( QPainter *painter, const QRectF &r )
{
	painter->save();
	painter->setRenderHint( QPainter::Antialiasing );
	double u = qMin( r.width(), r.height() );
	QPointF c = r.center();
	painter->setPen( QPen( QColor( 255, 45, 45 ), qMax( 1.5, u / 8.0 ), Qt::SolidLine, Qt::RoundCap ) );
	painter->drawLine( QPointF( c.x() - u * 0.42, c.y() + u * 0.42 ), QPointF( c.x() + u * 0.42, c.y() - u * 0.42 ) );
	painter->restore();
}

}

#endif // MUTEICONS_H
