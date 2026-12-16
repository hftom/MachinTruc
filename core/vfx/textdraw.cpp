#include <math.h>

#include <QFontMetricsF>
#include <QLineF>
#include <QPen>
#include <QPolygonF>
#include <QTextBoundaryFinder>

#include "vfx/textdraw.h"



namespace TextDraw {

QFont makeFont( const QString &family, double pixels, bool bold, double spacing, bool italic )
{
	QFont font( family );
	font.setPixelSize( qMax( 4, qRound( pixels ) ) );
	font.setBold( bold );
	font.setItalic( italic );
	font.setStyleStrategy( QFont::ForceOutline );
	if ( spacing != 0 )
		font.setLetterSpacing( QFont::AbsoluteSpacing, spacing );
	return font;
}

Line makeLine( const QString &text, const QString &family, double pixels, bool bold, double spacing, int reveal, bool italic )
{
	QFont font = makeFont( family, pixels, bold, spacing, italic );
	QFontMetricsF metrics( font );
	Line line;
	line.font = font;
	line.path.addText( 0, 0, font, text );
	line.width = text.isEmpty() ? 0 : metrics.horizontalAdvance( text ) - (spacing > 0 ? spacing : 0);
	line.ascent = text.isEmpty() ? 0 : metrics.ascent();
	line.descent = text.isEmpty() ? 0 : metrics.descent();
	if ( text.isEmpty() || reveal == WHOLE )
		return line;

	// where the parts begin and end
	QVector<int> cuts;
	cuts << 0;
	if ( reveal == TYPEWRITER || reveal == LETTERS || reveal == FLYING || reveal == DECODE || reveal == OUTLINE || reveal == BOUNCE ) {
		// letters as seen, not the code units
		QTextBoundaryFinder finder( QTextBoundaryFinder::Grapheme, text );
		int pos;
		while ( (pos = finder.toNextBoundary()) > 0 )
			cuts << pos;
	}
	else if ( reveal == WORDS ) {
		for ( int i = 1; i < text.size(); ++i ) {
			if ( !text[i].isSpace() && text[i - 1].isSpace() )
				cuts << i;
		}
		cuts << text.size();
	}
	else
		cuts << text.size();

	for ( int i = 0; i + 1 < cuts.count(); ++i ) {
		Unit u;
		double x = metrics.horizontalAdvance( text.left( cuts[i] ) );
		u.text = text.mid( cuts[i], cuts[i + 1] - cuts[i] );
		u.path.addText( x, 0, font, u.text );
		u.end = metrics.horizontalAdvance( text.left( cuts[i + 1] ) );
		line.units << u;
	}
	return line;
}

void fillWithShadow( QPainter &p, const QPainterPath &path, const QColor &color, double shadow, const Outline *outline )
{
	if ( shadow > 0 ) {
		// a few translucent copies make a soft edge
		QColor dark( 0, 0, 0, 32 );
		const double offsets[][2] = { { 1.0, 1.6 }, { 1.6, 1.0 }, { 0.4, 1.0 }, { 1.0, 0.4 }, { 1.0, 1.0 } };
		for ( int i = 0; i < 5; ++i )
			p.fillPath( path.translated( offsets[i][0] * shadow, offsets[i][1] * shadow ), dark );
	}
	if ( outline && outline->width > 0 && outline->color.alpha() > 0 ) {
		// around the letters, under the fill: only the half of it which is outside shows
		QPen pen( outline->color, outline->width * 2 );
		pen.setJoinStyle( Qt::RoundJoin );
		p.strokePath( path, pen );
	}
	p.fillPath( path, color );
}

void drawLine( QPainter &p, const Line &line, double x, double baseline, const QColor &color, const QRectF &clip, double opacity, double shadow, const Outline *outline )
{
	if ( line.width <= 0 || opacity <= 0 || clip.width() <= 0 || clip.height() <= 0 )
		return;
	p.save();
	p.setClipRect( clip, Qt::IntersectClip );
	p.setOpacity( opacity );
	p.translate( x, baseline );
	fillWithShadow( p, line.path, color, shadow, outline );
	p.restore();
}

// a number between 0 and 1 which belongs to a letter and a use, always the same ones
double chance( int rank, int use )
{
	quint32 h = quint32( rank + 1 ) * 374761393u + quint32( use ) * 668265263u;
	h = ( h ^ ( h >> 13 ) ) * 1274126177u;
	h ^= h >> 16;
	h = ( h ^ ( h >> 15 ) ) * 2246822519u;
	h ^= h >> 13;
	return h / 4294967295.0;
}

// where a flying letter comes from: a point of the edge of the picture, in the direction it is given
static QPointF edgePoint( int rank, const QSizeF &frame, double margin )
{
	double angle = 2 * M_PI * chance( rank, 1 );
	double dx = cos( angle ), dy = sin( angle );
	double hw = frame.width() / 2 + margin, hh = frame.height() / 2 + margin;
	double t = qMin( fabs( dx ) > 1e-9 ? hw / fabs( dx ) : 1e12, fabs( dy ) > 1e-9 ? hh / fabs( dy ) : 1e12 );
	return QPointF( frame.width() / 2 + dx * t, frame.height() / 2 + dy * t );
}

// a letter to be taken for the one which is looked for: of the same kind, and not the same
static QChar scrambledLetter( QChar real, double r )
{
	static const QString upper( "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789" ), lower( "abcdefghijklmnopqrstuvwxyz" ),
		digits( "0123456789" ), other( "#$%&*+=<>?@/\\" );
	const QString &pool = real.isUpper() ? upper : (real.isLower() ? lower : (real.isDigit() ? digits : other));
	int i = qMin( int( r * pool.size() ), pool.size() - 1 );
	if ( pool[i] == real )
		i = ( i + 1 ) % pool.size();
	return pool[i];
}

// a ball dropped: gets to 1, bounces back a little, three times
static double bounceOut( double t )
{
	const double n = 7.5625, d = 2.75;
	if ( t < 1 / d )
		return n * t * t;
	if ( t < 2 / d ) {
		t -= 1.5 / d;
		return n * t * t + 0.75;
	}
	if ( t < 2.5 / d ) {
		t -= 2.25 / d;
		return n * t * t + 0.9375;
	}
	t -= 2.625 / d;
	return n * t * t + 0.984375;
}

// the first part, from 0 to 1, of the outlines of a shape, each of them from its own start
static QPainterPath partialOutline( const QPainterPath &shape, double part )
{
	QPainterPath out;
	foreach ( const QPolygonF &poly, shape.toSubpathPolygons( QTransform() ) ) {
		double total = 0;
		for ( int i = 1; i < poly.count(); ++i )
			total += QLineF( poly[i - 1], poly[i] ).length();
		double left = total * part;
		if ( poly.isEmpty() || left <= 0 )
			continue;
		out.moveTo( poly[0] );
		for ( int i = 1; i < poly.count() && left > 0; ++i ) {
			QLineF segment( poly[i - 1], poly[i] );
			if ( segment.length() <= left ) {
				out.lineTo( poly[i] );
				left -= segment.length();
			}
			else {
				out.lineTo( segment.pointAt( left / segment.length() ) );
				left = 0;
			}
		}
	}
	return out;
}

// The letters, words or lines of the title appearing one after the other.
// "progress" counts them from the first one of the title, "first" is the rank
// of the first one of this line. The flying letters need the size of the picture
// (in square pixels) and the rank of the letter in the title.
void drawUnits( QPainter &p, const Line &line, double x, double baseline, const QColor &color, double shadow,
	int reveal, double progress, int first, const QSizeF &frame, int rank, const QColor &accent, const QPointF &origin, const Outline *outline )
{
	for ( int i = 0; i < line.units.count(); ++i ) {
		double shown = qBound( 0.0, progress - first - i, 1.0 );
		if ( reveal == TYPEWRITER )
			shown = shown >= 1.0 ? 1.0 : 0.0;
		if ( shown <= 0 )
			continue;
		if ( reveal == DECODE && shown < 1.0 && !line.units[i].text.trimmed().isEmpty() ) {
			// other letters, changing ten times, in the color of the accent, then the right one
			int step = int( shown * 10 );
			QPainterPath glyph;
			glyph.addText( 0, 0, line.font, QString( scrambledLetter( line.units[i].text[0], chance( rank + i, 10 + step ) ) ) );
			// centered on the place of the letter
			double shift = line.units[i].path.boundingRect().center().x() - glyph.boundingRect().center().x();
			p.save();
			p.setOpacity( qMin( 1.0, shown * 6 ) );
			p.translate( x + shift, baseline );
			fillWithShadow( p, glyph, accent.isValid() ? accent : color, shadow, outline );
			p.restore();
			continue;
		}
		if ( reveal == OUTLINE && shown < 1.0 ) {
			// the outline is drawn, then the letter fills and the outline goes
			double fill = qBound( 0.0, ( shown - 0.55 ) / 0.45, 1.0 );
			p.save();
			p.translate( x, baseline );
			if ( fill > 0 ) {
				p.setOpacity( fill );
				fillWithShadow( p, line.units[i].path, color, shadow, outline );
			}
			QPen pen( accent.isValid() ? accent : color, qMax( 1.5, line.ascent * 0.035 ) );
			pen.setCapStyle( Qt::RoundCap );
			pen.setJoinStyle( Qt::RoundJoin );
			p.setOpacity( 1.0 - fill );
			p.setPen( pen );
			p.setBrush( Qt::NoBrush );
			p.drawPath( partialOutline( line.units[i].path, qMin( 1.0, shown / 0.6 ) ) );
			p.restore();
			continue;
		}
		if ( reveal == BOUNCE ) {
			// dropped from above its place, it bounces on the baseline
			double fall = 1.6 * line.ascent * ( 1.0 - bounceOut( shown ) );
			p.save();
			p.setOpacity( qMin( 1.0, shown * 8 ) );
			p.translate( x, baseline - fall );
			fillWithShadow( p, line.units[i].path, color, shadow, outline );
			p.restore();
			continue;
		}
		if ( reveal == FLYING ) {
			QRectF box = line.units[i].path.boundingRect();
			if ( box.isEmpty() )
				continue;
			// from the edge of the picture to its place, spinning a little or a lot: slowing down as it arrives
			double e = 1.0 - pow( 1.0 - shown, 2 );
			int letter = rank + i;
			QPointF centre = box.center();
			QPointF from = edgePoint( letter, frame, line.ascent ) - origin - QPointF( x, baseline );
			double turns = ( 0.5 + 2.0 * chance( letter, 2 ) ) * ( chance( letter, 3 ) < 0.5 ? -1 : 1 );
			double size = 0.4 + 0.6 * e;
			p.save();
			p.setOpacity( qMin( 1.0, shown * 8 ) );
			p.translate( x, baseline );
			p.translate( centre + ( from - centre ) * ( 1.0 - e ) );
			p.rotate( ( 1.0 - e ) * turns * 360.0 );
			p.scale( size, size );
			p.translate( -centre );
			fillWithShadow( p, line.units[i].path, color, shadow, outline );
			p.restore();
			continue;
		}
		double rise = reveal == TYPEWRITER || reveal == DECODE ? 0 : pow( 1.0 - shown, 2 ) * 0.5 * line.ascent;
		p.save();
		p.setOpacity( shown );
		p.translate( x, baseline + rise );
		fillWithShadow( p, line.units[i].path, color, shadow, outline );
		p.restore();
	}
	// the cursor of the typewriter follows the last letter while it types
	if ( reveal == TYPEWRITER ) {
		int typed = (int)progress - first;
		if ( typed >= 0 && typed < line.units.count() ) {
			double end = typed > 0 ? line.units[typed - 1].end : 0;
			p.fillRect( QRectF( x + end + 0.05 * line.ascent, baseline - line.ascent * 0.85, qMax( 2.0, line.ascent * 0.07 ), line.ascent ), color );
		}
	}
}

}
