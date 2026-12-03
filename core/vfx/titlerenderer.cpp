#include <math.h>

#include <QCoreApplication>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>

#include "titlerenderer.h"



TitleSpec::TitleSpec()
	: style( BAR ),
	title( QCoreApplication::translate( "TitleSpec", "First Last" ) ),
	subtitle( QCoreApplication::translate( "TitleSpec", "Position" ) ),
	family( "Sans Serif" ),
	textColor( 255, 255, 255 ),
	accentColor( 255, 176, 0 ),
	size( 100 ),
	xOffset( 0 ),
	yOffset( 0 ),
	inDuration( 0.8 ),
	outDuration( 0.6 )
{
}



TitleSpec TitleSpec::preset( int style )
{
	TitleSpec s;
	s.style = style;
	switch ( style ) {
		case BOX:
			s.accentColor = QColor( 20, 110, 220 );
			break;
		case UNDERLINE:
			s.accentColor = QColor( 235, 235, 235 );
			break;
		case CENTERED:
			s.title = QCoreApplication::translate( "TitleSpec", "TITLE" );
			s.subtitle = QCoreApplication::translate( "TitleSpec", "Subtitle" );
			s.accentColor = QColor( 220, 220, 220 );
			s.inDuration = 1.4;
			s.outDuration = 1.0;
			break;
		default:
			break;
	}
	return s;
}



// progress of a part of the animation, from "from" to "to" of the whole, eased out
static double part( double v, double from, double to )
{
	double t = qBound( 0.0, (v - from) / (to - from), 1.0 );
	return 1.0 - pow( 1.0 - t, 3 );
}



// 0 hidden, 1 fully shown: grows at the beginning and shrinks at the end
static double visibility( const TitleSpec &spec, double time, double length )
{
	double v = 1.0;
	if ( spec.inDuration > 0 )
		v = qMin( v, time / spec.inDuration );
	if ( spec.outDuration > 0 )
		v = qMin( v, (length - time) / spec.outDuration );
	return qBound( 0.0, v, 1.0 );
}



double TitleRenderer::state( const TitleSpec &spec, double time, double length )
{
	// the letters of the centered title keep drifting apart
	if ( spec.style == TitleSpec::CENTERED )
		return time;
	return visibility( spec, time, length );
}



namespace {

struct Line {
	QPainterPath path;  // baseline at the origin, starting at x = 0
	double width, ascent, descent;
};

Line makeLine( const QString &text, const QString &family, double pixels, bool bold, double spacing )
{
	QFont font( family );
	font.setPixelSize( qMax( 4, qRound( pixels ) ) );
	font.setBold( bold );
	font.setStyleStrategy( QFont::ForceOutline );
	if ( spacing != 0 )
		font.setLetterSpacing( QFont::AbsoluteSpacing, spacing );
	QFontMetricsF metrics( font );
	Line line;
	line.path.addText( 0, 0, font, text );
	line.width = text.isEmpty() ? 0 : metrics.horizontalAdvance( text ) - (spacing > 0 ? spacing : 0);
	line.ascent = text.isEmpty() ? 0 : metrics.ascent();
	line.descent = text.isEmpty() ? 0 : metrics.descent();
	return line;
}

// Text drawn only where it is inside the clip rectangle. A shadow, when it has
// no background of its own, keeps it readable on bright images.
void drawLine( QPainter &p, const Line &line, double x, double baseline, const QColor &color, const QRectF &clip, double opacity, double shadow = 0 )
{
	if ( line.width <= 0 || opacity <= 0 || clip.width() <= 0 || clip.height() <= 0 )
		return;
	p.save();
	p.setClipRect( clip );
	p.setOpacity( opacity );
	p.translate( x, baseline );
	if ( shadow > 0 ) {
		// a few translucent copies make a soft edge
		QColor dark( 0, 0, 0, 32 );
		const double offsets[][2] = { { 1.0, 1.6 }, { 1.6, 1.0 }, { 0.4, 1.0 }, { 1.0, 0.4 }, { 1.0, 1.0 } };
		for ( int i = 0; i < 5; ++i )
			p.fillPath( line.path.translated( offsets[i][0] * shadow, offsets[i][1] * shadow ), dark );
	}
	p.fillPath( line.path, color );
	p.restore();
}

}



QImage TitleRenderer::render( const TitleSpec &spec, int width, int height, double sar,
	double time, double length, QRect &area, QRectF &layout )
{
	area = QRect();
	layout = QRectF();
	if ( width < 1 || height < 1 )
		return QImage();
	if ( sar <= 0 )
		sar = 1;

	// laid out in square pixels, squeezed horizontally when drawn
	double w = width * sar, h = height;
	double u = h / 1080.0 * qMax( 1.0, spec.size ) / 100.0;
	double v = visibility( spec, time, length );
	double dx = spec.xOffset / 100.0 * w, dy = spec.yOffset / 100.0 * h;

	bool centered = spec.style == TitleSpec::CENTERED;
	// letters slowly drifting apart
	double drift = centered ? qMax( 0.0, time ) / qMax( length, 0.1 ) : 0;
	Line title = makeLine( spec.title, spec.family, (centered ? 130 : 62) * u, true, centered ? (6 + 18 * drift) * u : 0 );
	Line sub = makeLine( spec.subtitle, spec.family, (centered ? 48 : 42) * u, false, centered ? (3 + 5 * drift) * u : 0 );

	// margin of the lower thirds
	double left = 0.07 * w + dx, bottom = 0.87 * h + dy;
	double gap = 8 * u, pad = 22 * u, bar = 10 * u, shadow = 2.5 * u;
	double titleHeight = title.ascent + title.descent, subHeight = sub.ascent + sub.descent;
	double textHeight = titleHeight + (subHeight > 0 ? gap + subHeight : 0);
	double textWidth = qMax( title.width, sub.width );

	switch ( spec.style ) {
		case TitleSpec::BOX:
			layout = QRectF( left, bottom - titleHeight - subHeight - 2 * pad, qMax( title.width, sub.width ) + 2 * pad, titleHeight + subHeight + 2 * pad );
			break;
		case TitleSpec::UNDERLINE:
			layout = QRectF( left, bottom - textHeight - 2 * gap, textWidth, textHeight + 2 * gap );
			break;
		case TitleSpec::CENTERED:
			layout = QRectF( w / 2 - textWidth / 2 + dx, h / 2 - textHeight / 2 + dy, textWidth, textHeight );
			break;
		default:
			layout = QRectF( left, bottom - textHeight, bar + pad + textWidth, textHeight );
	}

	// room for the italic overhangs, and for the lines
	double margin = 24 * u + 2;
	QRectF bounds = layout.adjusted( -margin, -margin, margin, margin );
	QRectF pixels( bounds.x() / sar, bounds.y(), bounds.width() / sar, bounds.height() );
	area = pixels.toAlignedRect() & QRect( 0, 0, width, height );
	layout = QRectF( layout.x() / sar, layout.y(), layout.width() / sar, layout.height() );
	if ( area.isEmpty() || v <= 0 )
		return QImage();

	QImage image( area.size(), QImage::Format_ARGB32_Premultiplied );
	image.fill( Qt::transparent );
	QPainter p( &image );
	p.setRenderHints( QPainter::Antialiasing );
	p.translate( -area.x(), -area.y() );
	p.scale( 1.0 / sar, 1.0 );

	switch ( spec.style ) {
		case TitleSpec::BAR: {
			double top = bottom - textHeight;
			// the bar grows, then the lines slide out of it
			double grow = part( v, 0.0, 0.4 );
			p.fillRect( QRectF( left, top + textHeight * (1 - grow) / 2, bar, textHeight * grow ), spec.accentColor );
			double x = left + bar + pad;
			QRectF clip( left + bar, top - margin, w, textHeight + 2 * margin );
			double a = part( v, 0.3, 0.85 ), b = part( v, 0.45, 1.0 );
			drawLine( p, title, x - (1 - a) * (title.width + pad), top + title.ascent, spec.textColor, clip, a, shadow );
			drawLine( p, sub, x - (1 - b) * (sub.width + pad), top + titleHeight + gap + sub.ascent, spec.textColor, clip, b, shadow );
			break;
		}
		case TitleSpec::BOX: {
			double top = bottom - titleHeight - subHeight - 2 * pad;
			double wipe = part( v, 0.0, 0.55 );
			QRectF first( left, top, (title.width + 2 * pad) * wipe, titleHeight + pad );
			p.fillRect( first, spec.accentColor );
			drawLine( p, title, left + pad, top + pad / 2 + title.ascent, spec.textColor, first, part( v, 0.35, 0.8 ) );
			if ( subHeight > 0 ) {
				double second_wipe = part( v, 0.35, 0.9 );
				QRectF second( left, first.bottom(), (sub.width + 2 * pad) * second_wipe, subHeight + pad );
				QColor dark( 20, 20, 24, 225 );
				p.fillRect( second, dark );
				drawLine( p, sub, left + pad, second.top() + pad / 2 + sub.ascent, spec.textColor, second, part( v, 0.6, 1.0 ) );
			}
			break;
		}
		case TitleSpec::UNDERLINE: {
			double line = bottom - subHeight - gap;
			double grow = part( v, 0.0, 0.55 );
			double thickness = qMax( 2.0, 5 * u );
			p.fillRect( QRectF( left + shadow, line + shadow, textWidth * grow, thickness ), QColor( 0, 0, 0, 110 ) );
			p.fillRect( QRectF( left, line, textWidth * grow, thickness ), spec.accentColor );
			// the title rises from the line, the subtitle drops from it
			double a = part( v, 0.35, 0.85 ), b = part( v, 0.5, 1.0 );
			double titleBase = line - gap - title.descent;
			drawLine( p, title, left, titleBase + (1 - a) * titleHeight, spec.textColor,
				QRectF( left - margin, line - titleHeight - gap - margin, w, titleHeight + gap + margin ), a, shadow );
			drawLine( p, sub, left, line + gap + sub.ascent - (1 - b) * subHeight, spec.textColor,
				QRectF( left - margin, line + thickness, w, subHeight + gap + margin ), b, shadow );
			break;
		}
		default: {
			double top = h / 2 - textHeight / 2 + dy;
			double cx = w / 2 + dx;
			QRectF all( 0, 0, w, h );
			drawLine( p, title, cx - title.width / 2, top + title.ascent, spec.textColor, all, part( v, 0.0, 0.8 ), 1.4 * shadow );
			drawLine( p, sub, cx - sub.width / 2, top + titleHeight + gap + sub.ascent, spec.accentColor, all, part( v, 0.35, 1.0 ), shadow );
		}
	}
	p.end();

	return image.convertToFormat( QImage::Format_ARGB32 );
}
