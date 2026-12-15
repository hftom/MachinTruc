#include <math.h>

#include <QCoreApplication>
#include <QFont>
#include <QFontMetricsF>
#include <QList>
#include <QMutex>
#include <QPair>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QStringList>
#include <QTextBoundaryFinder>
#include <QVector>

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
	outDuration( 0.6 ),
	reveal( WHOLE ),
	seed( 0 ),
	tickerSpeed( 100 ),
	tickerRepeat( true ),
	counterFrom( 0 ),
	counterTo( 1000 ),
	counterDecimals( 0 ),
	counterDuration( 2.0 ),
	credits( QCoreApplication::translate( "TitleSpec", "# Cast\nThe journalist : First Last\nThe witness : First Last\n\n# Crew\nDirector : First Last\nCamera : First Last\nEditing : First Last\n\nThanks for watching" ) )
{
}



TitleSpec TitleSpec::preset( int number )
{
	TitleSpec s;
	switch ( number ) {
		case PRESETBOX:
			s.style = BOX;
			s.accentColor = QColor( 20, 110, 220 );
			break;
		case PRESETUNDERLINE:
			s.style = UNDERLINE;
			s.accentColor = QColor( 235, 235, 235 );
			break;
		case PRESETCENTERED:
		case PRESETTYPEWRITER:
		case PRESETFLYING:
		case PRESETDECODE:
		case PRESETOUTLINE:
		case PRESETBOUNCE:
			s.style = CENTERED;
			s.title = QCoreApplication::translate( "TitleSpec", "TITLE" );
			s.subtitle = QCoreApplication::translate( "TitleSpec", "Subtitle" );
			s.accentColor = QColor( 220, 220, 220 );
			s.inDuration = 1.4;
			s.outDuration = 1.0;
			if ( number == PRESETTYPEWRITER ) {
				s.reveal = TYPEWRITER;
				s.family = "Monospace";
				s.inDuration = 2.0;
				s.outDuration = 0.5;
			}
			else if ( number == PRESETFLYING ) {
				s.reveal = FLYING;
				s.inDuration = 2.2;
				s.outDuration = 1.6;
			}
			else if ( number == PRESETDECODE ) {
				s.reveal = DECODE;
				// the letters which are not yet the right ones, and the subtitle, are green
				s.accentColor = QColor( 90, 255, 140 );
				s.inDuration = 2.0;
				s.outDuration = 1.0;
			}
			else if ( number == PRESETOUTLINE ) {
				s.reveal = OUTLINE;
				// the outline, and the subtitle, are amber
				s.accentColor = QColor( 255, 190, 60 );
				s.inDuration = 2.4;
				s.outDuration = 1.0;
			}
			else if ( number == PRESETBOUNCE ) {
				s.reveal = BOUNCE;
				s.inDuration = 2.0;
				s.outDuration = 1.0;
			}
			break;
		case PRESETTICKER:
			s.style = TICKER;
			s.title = QCoreApplication::translate( "TitleSpec", "The text of the ticker goes by from the right to the left of the picture" );
			s.subtitle = QCoreApplication::translate( "TitleSpec", "NEWS" );
			s.accentColor = QColor( 205, 30, 40 );
			s.inDuration = 0.6;
			s.outDuration = 0.6;
			break;
		case PRESETCOUNTER:
			s.style = COUNTER;
			s.title = "#";
			s.subtitle = QCoreApplication::translate( "TitleSpec", "Views" );
			s.counterTo = 12500;
			s.counterDuration = 2.5;
			s.accentColor = QColor( 70, 200, 255 );
			s.inDuration = 0.8;
			s.outDuration = 0.6;
			break;
		case PRESETCREDITS:
			s.style = CREDITS;
			s.accentColor = QColor( 255, 196, 70 );
			break;
		case PRESETSUBTITLES:
			s.style = SUBTITLES;
			// background of the text
			s.accentColor = QColor( 0, 0, 0, 150 );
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
	// Times are rounded: the end of the appearance, exactly on a frame, must
	// not come out as 0.9999999, which would still miss the last letter.
	if ( v > 1.0 - 1e-4 )
		return 1.0;
	return qMax( 0.0, v );
}



double TitleRenderer::counterValue( const TitleSpec &spec, double time )
{
	// slowing down as it gets there
	double p = qBound( 0.0, time / qMax( spec.counterDuration, 0.01 ), 1.0 );
	double e = 1.0 - pow( 1.0 - p, 3 );
	return spec.counterFrom + ( spec.counterTo - spec.counterFrom ) * e;
}



// where the "#" of the title is, the number goes; a title without one is written after the number
QString TitleRenderer::counterText( const TitleSpec &spec, double value )
{
	int decimals = qBound( 0, spec.counterDecimals, 6 );
	QString number = QLocale().toString( value, 'f', decimals );
	QString pattern = spec.title.simplified();
	if ( pattern.contains( '#' ) )
		return QString( pattern ).replace( pattern.indexOf( '#' ), 1, number ).remove( QChar( 0 ) );
	return pattern.isEmpty() ? number : number + " " + pattern;
}



double TitleRenderer::state( const TitleSpec &spec, double time, double length )
{
	// moving all the time: the credits scroll, and the letters of the
	// centered title keep drifting apart
	if ( spec.style == TitleSpec::CREDITS || spec.style == TitleSpec::CENTERED || spec.style == TitleSpec::TICKER )
		return time;
	if ( spec.style == TitleSpec::SUBTITLES )
		return 0;
	// the count, which goes on for a while, and the appearance: a step of the count is larger than the whole of the second
	if ( spec.style == TitleSpec::COUNTER )
		return qBound( 0.0, time / qMax( spec.counterDuration, 0.01 ), 1.0 ) * 1e6 + visibility( spec, time, length );
	return visibility( spec, time, length );
}



namespace {

// a part of a line which appears on its own: a letter, a word
struct Unit {
	QPainterPath path;
	QString text;
	double end;  // right side, where a cursor goes
};

struct Line {
	QPainterPath path;  // baseline at the origin, starting at x = 0
	double width, ascent, descent;
	QVector<Unit> units;
	QFont font;
};

QFont makeFont( const QString &family, double pixels, bool bold, double spacing, bool italic = false )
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

Line makeLine( const QString &text, const QString &family, double pixels, bool bold, double spacing, int reveal = TitleSpec::WHOLE )
{
	QFont font = makeFont( family, pixels, bold, spacing );
	QFontMetricsF metrics( font );
	Line line;
	line.font = font;
	line.path.addText( 0, 0, font, text );
	line.width = text.isEmpty() ? 0 : metrics.horizontalAdvance( text ) - (spacing > 0 ? spacing : 0);
	line.ascent = text.isEmpty() ? 0 : metrics.ascent();
	line.descent = text.isEmpty() ? 0 : metrics.descent();
	if ( text.isEmpty() || reveal == TitleSpec::WHOLE )
		return line;

	// where the parts begin and end
	QVector<int> cuts;
	cuts << 0;
	if ( reveal == TitleSpec::TYPEWRITER || reveal == TitleSpec::LETTERS || reveal == TitleSpec::FLYING || reveal == TitleSpec::DECODE || reveal == TitleSpec::OUTLINE || reveal == TitleSpec::BOUNCE ) {
		// letters as seen, not the code units
		QTextBoundaryFinder finder( QTextBoundaryFinder::Grapheme, text );
		int pos;
		while ( (pos = finder.toNextBoundary()) > 0 )
			cuts << pos;
	}
	else if ( reveal == TitleSpec::WORDS ) {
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

void fillWithShadow( QPainter &p, const QPainterPath &path, const QColor &color, double shadow )
{
	if ( shadow > 0 ) {
		// a few translucent copies make a soft edge
		QColor dark( 0, 0, 0, 32 );
		const double offsets[][2] = { { 1.0, 1.6 }, { 1.6, 1.0 }, { 0.4, 1.0 }, { 1.0, 0.4 }, { 1.0, 1.0 } };
		for ( int i = 0; i < 5; ++i )
			p.fillPath( path.translated( offsets[i][0] * shadow, offsets[i][1] * shadow ), dark );
	}
	p.fillPath( path, color );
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
	fillWithShadow( p, line.path, color, shadow );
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
QPointF edgePoint( int rank, const QSizeF &frame, double margin )
{
	double angle = 2 * M_PI * chance( rank, 1 );
	double dx = cos( angle ), dy = sin( angle );
	double hw = frame.width() / 2 + margin, hh = frame.height() / 2 + margin;
	double t = qMin( fabs( dx ) > 1e-9 ? hw / fabs( dx ) : 1e12, fabs( dy ) > 1e-9 ? hh / fabs( dy ) : 1e12 );
	return QPointF( frame.width() / 2 + dx * t, frame.height() / 2 + dy * t );
}

// a letter to be taken for the one which is looked for: of the same kind, and not the same
QChar scrambledLetter( QChar real, double r )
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
double bounceOut( double t )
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
QPainterPath partialOutline( const QPainterPath &shape, double part )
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
	int reveal, double progress, int first, const QSizeF &frame = QSizeF(), int rank = 0, const QColor &accent = QColor() )
{
	for ( int i = 0; i < line.units.count(); ++i ) {
		double shown = qBound( 0.0, progress - first - i, 1.0 );
		if ( reveal == TitleSpec::TYPEWRITER )
			shown = shown >= 1.0 ? 1.0 : 0.0;
		if ( shown <= 0 )
			continue;
		if ( reveal == TitleSpec::DECODE && shown < 1.0 && !line.units[i].text.trimmed().isEmpty() ) {
			// other letters, changing ten times, in the color of the accent, then the right one
			int step = int( shown * 10 );
			QPainterPath glyph;
			glyph.addText( 0, 0, line.font, QString( scrambledLetter( line.units[i].text[0], chance( rank + i, 10 + step ) ) ) );
			// centered on the place of the letter
			double shift = line.units[i].path.boundingRect().center().x() - glyph.boundingRect().center().x();
			p.save();
			p.setOpacity( qMin( 1.0, shown * 6 ) );
			p.translate( x + shift, baseline );
			fillWithShadow( p, glyph, accent.isValid() ? accent : color, shadow );
			p.restore();
			continue;
		}
		if ( reveal == TitleSpec::OUTLINE && shown < 1.0 ) {
			// the outline is drawn, then the letter fills and the outline goes
			double fill = qBound( 0.0, ( shown - 0.55 ) / 0.45, 1.0 );
			p.save();
			p.translate( x, baseline );
			if ( fill > 0 ) {
				p.setOpacity( fill );
				fillWithShadow( p, line.units[i].path, color, shadow );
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
		if ( reveal == TitleSpec::BOUNCE ) {
			// dropped from above its place, it bounces on the baseline
			double fall = 1.6 * line.ascent * ( 1.0 - bounceOut( shown ) );
			p.save();
			p.setOpacity( qMin( 1.0, shown * 8 ) );
			p.translate( x, baseline - fall );
			fillWithShadow( p, line.units[i].path, color, shadow );
			p.restore();
			continue;
		}
		if ( reveal == TitleSpec::FLYING ) {
			QRectF box = line.units[i].path.boundingRect();
			if ( box.isEmpty() )
				continue;
			// from the edge of the picture to its place, spinning a little or a lot: slowing down as it arrives
			double e = 1.0 - pow( 1.0 - shown, 2 );
			int letter = rank + i;
			QPointF centre = box.center();
			QPointF from = edgePoint( letter, frame, line.ascent ) - QPointF( x, baseline );
			double turns = ( 0.5 + 2.0 * chance( letter, 2 ) ) * ( chance( letter, 3 ) < 0.5 ? -1 : 1 );
			double size = 0.4 + 0.6 * e;
			p.save();
			p.setOpacity( qMin( 1.0, shown * 8 ) );
			p.translate( x, baseline );
			p.translate( centre + ( from - centre ) * ( 1.0 - e ) );
			p.rotate( ( 1.0 - e ) * turns * 360.0 );
			p.scale( size, size );
			p.translate( -centre );
			fillWithShadow( p, line.units[i].path, color, shadow );
			p.restore();
			continue;
		}
		double rise = reveal == TitleSpec::TYPEWRITER || reveal == TitleSpec::DECODE ? 0 : pow( 1.0 - shown, 2 ) * 0.5 * line.ascent;
		p.save();
		p.setOpacity( shown );
		p.translate( x, baseline + rise );
		fillWithShadow( p, line.units[i].path, color, shadow );
		p.restore();
	}
	// the cursor of the typewriter follows the last letter while it types
	if ( reveal == TitleSpec::TYPEWRITER ) {
		int typed = (int)progress - first;
		if ( typed >= 0 && typed < line.units.count() ) {
			double end = typed > 0 ? line.units[typed - 1].end : 0;
			p.fillRect( QRectF( x + end + 0.05 * line.ascent, baseline - line.ascent * 0.85, qMax( 2.0, line.ascent * 0.07 ), line.ascent ), color );
		}
	}
}

// Credits are drawn with the glyph cache of Qt: much faster than outlines, and
// there may be hundreds of lines.
struct Cell {
	QString text;
	QFont font;
	double width;
};

Cell makeCell( const QString &text, const QString &family, double pixels, bool bold, double spacing, bool italic = false )
{
	Cell c;
	c.text = text;
	c.font = makeFont( family, pixels, bold, spacing, italic );
	c.font.setStyleStrategy( QFont::PreferAntialias );
	c.width = QFontMetricsF( c.font ).horizontalAdvance( text ) - (spacing > 0 ? spacing : 0);
	return c;
}

void drawCell( QPainter &p, const Cell &cell, double x, double baseline, const QColor &color, double opacity, double shadow )
{
	p.setFont( cell.font );
	p.setOpacity( opacity );
	p.setPen( QColor( 0, 0, 0, 150 ) );
	p.drawText( QPointF( x + shadow, baseline + shadow ), cell.text );
	p.setPen( color );
	p.drawText( QPointF( x, baseline ), cell.text );
}

// What the options of a line of the credits change, written in braces at the
// start of the line: {size=120%, align=left, color=#ff8000}. Alone on its line,
// they hold for the following lines, up to {reset}.
struct RowStyle {
	RowStyle() : size( 1 ), opacity( 1 ), space( 0 ), width( 0.6 ), align( 0 ), bold( -1 ), italic( -1 ) {}
	double size;      // of the usual one of the kind of line
	double opacity;
	double space;     // empty room above, in rows
	double width;     // of a justified paragraph, as a part of the image
	int align;        // -1 left, 0 centered, 1 right, 2 justified (a paragraph, broken into lines of "width")
	int bold, italic; // -1: as the kind of line says
	QColor color;     // not valid: as the kind of line says
	QString family;   // empty: the one of the title

	bool operator==( const RowStyle &o ) const {
		return size == o.size && opacity == o.opacity && space == o.space && width == o.width && align == o.align
			&& bold == o.bold && italic == o.italic && color == o.color && family == o.family;
	}
};

bool optionNumber( const QString &value, double &number )
{
	// a percentage, the % sign being optional
	bool ok = false;
	number = QString( value ).remove( '%' ).trimmed().toDouble( &ok ) / 100.0;
	return ok;
}

void applyOptions( const QString &options, RowStyle &style, const TitleSpec &spec )
{
	foreach ( const QString &option, options.split( QRegularExpression( "[,;]" ), Qt::SkipEmptyParts ) ) {
		int equal = option.indexOf( '=' );
		const QString key = (equal < 0 ? option : option.left( equal )).trimmed().toLower();
		const QString value = equal < 0 ? QString() : option.mid( equal + 1 ).trimmed();
		const QString lower = value.toLower();
		// a flag alone means yes
		const int flag = (equal < 0 || lower == "yes" || lower == "true" || lower == "on" || lower == "1") ? 1
			: (lower == "no" || lower == "false" || lower == "off" || lower == "0") ? 0 : -1;
		double number;
		if ( key == "reset" )
			style = RowStyle();
		else if ( key == "size" && optionNumber( value, number ) )
			style.size = qBound( 0.1, number, 10.0 );
		else if ( key == "opacity" && optionNumber( value, number ) )
			style.opacity = qBound( 0.0, number, 1.0 );
		else if ( key == "space" && optionNumber( value, number ) )
			style.space = qBound( 0.0, number, 20.0 );
		else if ( key == "width" && optionNumber( value, number ) )
			style.width = qBound( 0.1, number, 1.0 );
		else if ( key == "align" ) {
			if ( lower == "left" )
				style.align = -1;
			else if ( lower == "right" )
				style.align = 1;
			else if ( lower == "justify" || lower == "justified" )
				style.align = 2;
			else if ( lower == "center" || lower == "centre" )
				style.align = 0;
		}
		else if ( key == "color" || key == "colour" ) {
			if ( lower == "accent" )
				style.color = spec.accentColor;
			else if ( lower == "text" )
				style.color = spec.textColor;
			else if ( QColor( value ).isValid() )
				style.color = QColor( value );
		}
		else if ( key == "bold" && flag >= 0 )
			style.bold = flag;
		else if ( key == "italic" && flag >= 0 )
			style.italic = flag;
		else if ( key == "font" && !value.isEmpty() )
			style.family = value;
		// what is not known is left alone
	}
}

struct Row {
	Row() : kind( 0 ), height( 0 ), before( 0 ), blockWidth( 0 ), align( 0 ), opacity( 1 ) {}
	Cell left, right;
	int kind;  // 0 empty, 1 centered, 2 role and name, 3 heading, 4 a line of a justified paragraph
	double height;
	double before;  // empty room above
	QVector<Cell> words;       // of a line of a paragraph,
	QVector<double> offsets;   // each one from the left of the paragraph
	double blockWidth;
	int align;
	double opacity;
	QColor color;  // not valid: the one of the kind of line
};

// What is needed to draw any part of the credits.
struct CreditsLayout {
	CreditsLayout() : cx( 0 ), u( 1 ), column( 0 ), widest( 1 ), sar( 1 ), x0( 0 ), margin( 0 ) {}
	TitleSpec spec;
	QVector<Row> rows;
	QVector<double> tops;  // of each row, without what is above it
	double cx, u, column, widest, sar;
	int x0;
	double margin;
};

// The layout of all the rows of the credits.
CreditsRoll* drawCredits( const TitleSpec &spec, int width, int height, double sar )
{
	double w = width * sar, h = height;
	double u = h / 1080.0 * qMax( 1.0, spec.size ) / 100.0;
	double cx = w / 2 + spec.xOffset / 100.0 * w;
	double column = 22 * u, margin = ceil( 8 * u ) + 2;

	QVector<Row> rows;
	double total = 0, widest = 1;

	// The lines of a justified paragraph follow each other in the text, to be
	// easier to read there: they make a paragraph together, up to a line which is
	// not one, or has other options. It is broken into lines of the width asked,
	// each one stretched to it but the last.
	QString paragraph;
	RowStyle paragraphStyle;
	auto flushParagraph = [&]() {
		if ( paragraph.isEmpty() )
			return;
		const RowStyle &style = paragraphStyle;
		const QString family = style.family.isEmpty() ? spec.family : style.family;
		const double k = style.size;
		const double block = style.width * w;
		QVector<Cell> words;
		foreach ( const QString &word, paragraph.split( QRegularExpression( "\\s+" ), Qt::SkipEmptyParts ) )
			words << makeCell( word, family, 42 * u * k, style.bold > 0, 0, style.italic > 0 );
		paragraph.clear();
		if ( words.isEmpty() )
			return;
		const double space = QFontMetricsF( words[0].font ).horizontalAdvance( QLatin1Char( ' ' ) );
		for ( int i = 0; i < words.count(); ) {
			int j = i;
			double used = 0;  // the words alone
			while ( j < words.count() && (j == i || used + words[j].width + (j - i) * space <= block) )
				used += words[j++].width;
			Row line;
			line.kind = 4;
			line.height = 56 * u * k;
			line.before = i == 0 ? style.space * 64 * u : 0;
			line.opacity = style.opacity;
			line.color = style.color;
			line.blockWidth = block;
			const double gap = (j < words.count() && j - i > 1) ? (block - used) / (j - i - 1) : space;
			double x = 0;
			for ( int n = i; n < j; ++n ) {
				line.words << words[n];
				line.offsets << x;
				x += words[n].width + gap;
			}
			total += line.before + line.height;
			rows << line;
			i = j;
		}
		widest = qMax( widest, block );
	};

	RowStyle held;
	foreach ( QString text, spec.credits.split( '\n' ) ) {
		text = text.trimmed();
		RowStyle style = held;
		if ( text.startsWith( "\\{" ) )
			text = text.mid( 1 );  // a brace which is the text
		else if ( text.startsWith( '{' ) ) {
			bool options = false;
			int end;
			while ( text.startsWith( '{' ) && (end = text.indexOf( '}' )) > 0 ) {
				applyOptions( text.mid( 1, end - 1 ), style, spec );
				text = text.mid( end + 1 ).trimmed();
				options = true;
			}
			// alone: for the lines which follow, and no row of its own
			if ( options && text.isEmpty() ) {
				flushParagraph();
				held = style;
				continue;
			}
		}

		if ( style.align == 2 && !text.isEmpty() && !text.startsWith( '#' ) ) {
			if ( !paragraph.isEmpty() && style == paragraphStyle )
				paragraph += ' ' + text;
			else {
				flushParagraph();
				paragraph = text;
				paragraphStyle = style;
			}
			continue;
		}
		flushParagraph();

		const QString family = style.family.isEmpty() ? spec.family : style.family;
		const double k = style.size;
		auto bold = [&style]( bool usual ) { return style.bold < 0 ? usual : style.bold > 0; };
		auto italic = [&style]() { return style.italic > 0; };
		Row row;
		row.kind = 1;
		row.height = 64 * u * k;
		row.before = style.space * 64 * u;
		row.align = style.align;
		row.opacity = style.opacity;
		row.color = style.color;
		int colon = text.indexOf( ':' );
		if ( text.isEmpty() ) {
			row.kind = 0;
			row.height = 44 * u;
		}
		else if ( text.startsWith( '#' ) ) {
			row.kind = 3;
			row.height = 96 * u * k;
			row.left = makeCell( text.mid( 1 ).trimmed(), family, 52 * u * k, bold( true ), 4 * u * k, italic() );
			widest = qMax( widest, row.left.width );
		}
		else if ( colon > 0 && colon < text.size() - 1 ) {
			row.kind = 2;
			row.left = makeCell( text.left( colon ).trimmed(), family, 38 * u * k, bold( false ), 0, italic() );
			row.right = makeCell( text.mid( colon + 1 ).trimmed(), family, 42 * u * k, bold( true ), 0, italic() );
			widest = qMax( widest, 2 * (qMax( row.left.width, row.right.width ) + column * k) );
		}
		else {
			row.left = makeCell( text, family, 42 * u * k, bold( false ), 0, italic() );
			widest = qMax( widest, row.left.width );
		}
		total += row.before + row.height;
		rows << row;
	}
	flushParagraph();

	double half = widest / 2 + margin + 4 * u;
	int x0 = qMax( 0, (int)floor( (cx - half) / sar ) );
	int x1 = qMin( width, (int)ceil( (cx + half) / sar ) );
	if ( x1 <= x0 || total <= 0 )
		return NULL;

	CreditsLayout *layout = new CreditsLayout();
	layout->spec = spec;
	layout->rows = rows;
	layout->cx = cx;
	layout->u = u;
	layout->column = column;
	layout->widest = widest;
	layout->sar = sar;
	layout->x0 = x0;
	layout->margin = margin;
	double y = margin;
	foreach ( const Row &row, rows ) {
		y += row.before;
		layout->tops << y;
		y += row.height;
	}

	CreditsRoll *roll = new CreditsRoll();
	roll->width = x1 - x0;
	roll->height = (int)ceil( total + 2 * margin );
	roll->left = x0;
	roll->margin = margin;
	roll->total = total;
	roll->layout = std::shared_ptr<const void>( layout, []( const void *p ) { delete static_cast<const CreditsLayout*>( p ); } );
	return roll;
}



// A big number which counts from a value to another, with a label under it. The digits have all the same
// width so that nothing moves while they change, and the number grows to the left, as the numbers of a counter do.
QImage renderCounter( const TitleSpec &spec, int width, int height, double sar, double time, double length, QRect &area, QRectF &layout )
{
	double w = width * sar, h = height;
	double u = h / 1080.0 * qMax( 1.0, spec.size ) / 100.0;
	double v = visibility( spec, time, length );
	if ( v <= 0 )
		return QImage();

	QFont font = makeFont( spec.family, 150 * u, true, 0 );
	QFontMetricsF metrics( font );
	double cell = 0;
	for ( int d = 0; d <= 9; ++d )
		cell = qMax( cell, metrics.horizontalAdvance( QChar( '0' + d ) ) );
	auto advance = [&]( QChar c ) { return c.isDigit() ? cell : metrics.horizontalAdvance( c ); };
	auto widthOf = [&]( const QString &s ) {
		double total = 0;
		for ( int i = 0; i < s.size(); ++i )
			total += advance( s[i] );
		return total;
	};

	// the text of a value is the number between what comes before and after it in the title
	double value = TitleRenderer::counterValue( spec, time );
	QString number = QLocale().toString( value, 'f', qBound( 0, spec.counterDecimals, 6 ) );
	QString around = TitleRenderer::counterText( spec, value );
	int at = around.indexOf( number );
	if ( at < 0 )
		at = 0;
	QString before = around.left( at ), after = around.mid( at + number.size() );
	// room for the longest of the numbers
	double room = qMax( widthOf( number ), qMax(
		widthOf( QLocale().toString( spec.counterFrom, 'f', qBound( 0, spec.counterDecimals, 6 ) ) ),
		widthOf( QLocale().toString( spec.counterTo, 'f', qBound( 0, spec.counterDecimals, 6 ) ) ) ) );
	double beforeWidth = widthOf( before ), afterWidth = widthOf( after );

	Line sub = makeLine( spec.subtitle.simplified(), spec.family, 48 * u, false, 3 * u );
	double gap = 8 * u;
	double numberHeight = metrics.ascent() + metrics.descent(), subHeight = sub.ascent + sub.descent;
	double textHeight = numberHeight + ( subHeight > 0 ? gap + subHeight : 0 );
	double top = h / 2 - textHeight / 2 + spec.yOffset / 100.0 * h;
	double total = qMax( room + beforeWidth + afterWidth, sub.width );
	double left = w / 2 + spec.xOffset / 100.0 * w - ( room + beforeWidth + afterWidth ) / 2;

	layout = QRectF( w / 2 + spec.xOffset / 100.0 * w - total / 2, top, total, textHeight );
	double margin = 24 * u + 2;
	QRectF pixels( ( layout.x() - margin ) / sar, layout.y() - margin, ( layout.width() + 2 * margin ) / sar, layout.height() + 2 * margin );
	area = pixels.toAlignedRect() & QRect( 0, 0, width, height );
	layout = QRectF( layout.x() / sar, layout.y(), layout.width() / sar, layout.height() );
	if ( area.isEmpty() )
		return QImage();

	QImage image( area.size(), QImage::Format_ARGB32_Premultiplied );
	image.fill( Qt::transparent );
	QPainter p( &image );
	p.setRenderHints( QPainter::Antialiasing );
	p.translate( -area.x(), -area.y() );
	p.scale( 1.0 / sar, 1.0 );

	// the number rises a little while it appears, the label comes after it
	double a = part( v, 0.0, 0.7 ), b = part( v, 0.3, 1.0 );
	double baseline = top + metrics.ascent() + ( 1.0 - a ) * 0.3 * metrics.ascent();
	// the number ends where the room ends: the digits come in on its left
	double right = left + beforeWidth + room;
	double x = right - widthOf( number ) - beforeWidth;
	QString text = before + number + after;
	// what is after the number stays where it is, what is before goes with it
	QPainterPath path;
	for ( int i = 0; i < text.size(); ++i ) {
		double w1 = metrics.horizontalAdvance( text[i] );
		if ( i == before.size() + number.size() )
			x = right;
		path.addText( x + ( advance( text[i] ) - w1 ) / 2, baseline, font, QString( text[i] ) );
		x += advance( text[i] );
	}
	p.save();
	p.setOpacity( a );
	fillWithShadow( p, path, spec.textColor, 3 * u );
	p.restore();
	double subX = w / 2 + spec.xOffset / 100.0 * w - sub.width / 2;
	drawLine( p, sub, subX, top + numberHeight + gap + sub.ascent, spec.accentColor, QRectF( 0, 0, w, h ), b, 2 * u );
	p.end();
	return image;
}

// A bar across the picture with a text going by from the right to the left, again and again: the
// title is the text, the subtitle is the label at the left end.
QImage renderTicker( const TitleSpec &spec, int width, int height, double sar, double time, double length, QRect &area, QRectF &layout )
{
	double w = width * sar, h = height;
	double u = h / 1080.0 * qMax( 1.0, spec.size ) / 100.0;
	QString text = spec.title.simplified();
	double v = visibility( spec, time, length );
	if ( text.isEmpty() || v <= 0 )
		return QImage();

	Cell cell = makeCell( text, spec.family, 40 * u, false, 0 );
	QString labelText = spec.subtitle.simplified();
	Cell label = makeCell( labelText, spec.family, 34 * u, true, 2 * u );
	QFontMetricsF metrics( cell.font ), labelMetrics( label.font );
	double barHeight = 76 * u;
	double bottom = 0.93 * h + spec.yOffset / 100.0 * h, top = bottom - barHeight;
	double labelWidth = labelText.isEmpty() ? 0 : label.width + 2 * 28 * u;
	double gap = 90 * u, item = cell.width + gap;
	// the speed is that of the picture, whatever its size: a distance in a second
	double speed = 280 * u * qBound( 1.0, spec.tickerSpeed, 1000.0 ) / 100.0;
	double gone = qMax( 0.0, time ) * speed;

	QRectF bar( 0, top, w, barHeight );
	layout = QRectF( bar.x() / sar, bar.y(), bar.width() / sar, bar.height() );
	area = layout.adjusted( -2, -4 * u - 2, 2, 4 * u + 2 ).toAlignedRect() & QRect( 0, 0, width, height );
	if ( area.isEmpty() )
		return QImage();

	QImage image( area.size(), QImage::Format_ARGB32_Premultiplied );
	image.fill( Qt::transparent );
	QPainter p( &image );
	p.setRenderHints( QPainter::Antialiasing | QPainter::TextAntialiasing );
	p.translate( -area.x(), -area.y() );
	p.scale( 1.0 / sar, 1.0 );

	// the bar grows from the bottom, then the texts appear
	double grow = part( v, 0.0, 0.5 ), content = part( v, 0.35, 1.0 );
	QRectF shown( 0, bottom - barHeight * grow, w, barHeight * grow );
	p.fillRect( shown, QColor( 18, 18, 22, 230 ) );
	p.fillRect( QRectF( 0, shown.top(), w, qMax( 2.0, 3 * u ) ), spec.accentColor );

	// the text, repeated, going by in what is left of the bar by the label
	p.save();
	p.setClipRect( QRectF( labelWidth, shown.top(), w - labelWidth, shown.height() ) );
	double baseline = top + barHeight / 2 + ( metrics.ascent() - metrics.descent() ) / 2;
	int first = qMax( 0, (int)floor( ( labelWidth + gone - w ) / item ) );
	int last = (int)ceil( gone / item ) - 1;
	// once: only the first time, then nothing more comes
	if ( !spec.tickerRepeat )
		last = qMin( last, 0 );
	for ( int k = first; k <= last; ++k ) {
		double x = w + k * item - gone;
		drawCell( p, cell, x, baseline, spec.textColor, content, 1.5 * u );
		// the dot which separates two passes of the text: none after the only one
		if ( spec.tickerRepeat ) {
			p.setPen( Qt::NoPen );
			p.setBrush( spec.accentColor );
			p.setOpacity( content );
			p.drawEllipse( QPointF( x + cell.width + gap / 2, top + barHeight / 2 ), 5 * u, 5 * u );
		}
	}
	p.restore();

	if ( labelWidth > 0 ) {
		p.fillRect( QRectF( 0, shown.top(), labelWidth, shown.height() ), spec.accentColor );
		// readable on whichever color it is
		QColor ink = spec.accentColor.lightness() < 140 ? QColor( 255, 255, 255 ) : QColor( 20, 20, 24 );
		double labelBaseline = top + barHeight / 2 + ( labelMetrics.ascent() - labelMetrics.descent() ) / 2;
		p.save();
		p.setClipRect( QRectF( 0, shown.top(), labelWidth, shown.height() ) );
		drawCell( p, label, 28 * u, labelBaseline, ink, content, 0 );
		p.restore();
	}
	p.end();
	return image;
}

// centered at the bottom, long lines are broken
QImage renderSubtitle( const TitleSpec &spec, int width, int height, double sar, QRect &area, QRectF &layout )
{
	double w = width * sar, h = height;
	double u = h / 1080.0 * qMax( 1.0, spec.size ) / 100.0;
	QFont font = makeFont( spec.family, 46 * u, false, 0 );
	QFontMetricsF metrics( font );
	double maxWidth = 0.84 * w;

	QStringList lines;
	foreach ( QString text, spec.caption.split( '\n' ) ) {
		QString line;
		foreach ( QString word, text.split( ' ', Qt::SkipEmptyParts ) ) {
			QString longer = line.isEmpty() ? word : line + " " + word;
			if ( !line.isEmpty() && metrics.horizontalAdvance( longer ) > maxWidth ) {
				lines << line;
				line = word;
			}
			else
				line = longer;
		}
		if ( !line.isEmpty() )
			lines << line;
	}

	double pad = 16 * u, step = metrics.lineSpacing() * 1.12;
	double widest = 1;
	foreach ( const QString &line, lines )
		widest = qMax( widest, metrics.horizontalAdvance( line ) );
	double cx = w / 2 + spec.xOffset / 100.0 * w;
	double bottom = 0.93 * h + spec.yOffset / 100.0 * h;
	double top = bottom - qMax( 1, lines.count() ) * step;
	QRectF box( cx - widest / 2 - pad, top, widest + 2 * pad, bottom - top );
	layout = QRectF( box.x() / sar, box.y(), box.width() / sar, box.height() );
	area = layout.adjusted( -4 * u - 2, -4 * u - 2, 4 * u + 2, 4 * u + 2 ).toAlignedRect() & QRect( 0, 0, width, height );
	if ( area.isEmpty() || lines.isEmpty() )
		return QImage();

	QImage image( area.size(), QImage::Format_ARGB32_Premultiplied );
	image.fill( Qt::transparent );
	QPainter p( &image );
	p.setRenderHints( QPainter::Antialiasing );
	p.translate( -area.x(), -area.y() );
	p.scale( 1.0 / sar, 1.0 );
	for ( int i = 0; i < lines.count(); ++i ) {
		double lw = metrics.horizontalAdvance( lines[i] );
		p.fillRect( QRectF( cx - lw / 2 - pad, top + i * step, lw + 2 * pad, step ), spec.accentColor );
		QPainterPath path;
		path.addText( cx - lw / 2, top + i * step + (step - metrics.height()) / 2 + metrics.ascent(), font, lines[i] );
		fillWithShadow( p, path, spec.textColor, 2.0 * u );
	}
	p.end();
	return image;
}

}



QImage CreditsRoll::draw( int first, int count ) const
{
	const CreditsLayout *l = static_cast<const CreditsLayout*>( layout.get() );
	if ( !l || count < 1 || width < 1 )
		return QImage();
	QImage image( width, count, QImage::Format_ARGB32_Premultiplied );
	if ( image.isNull() )
		return image;
	image.fill( Qt::transparent );
	QPainter p( &image );
	p.setRenderHints( QPainter::Antialiasing | QPainter::TextAntialiasing );
	p.translate( -l->x0, -first );
	p.scale( 1.0 / l->sar, 1.0 );

	const double u = l->u, cx = l->cx, widest = l->widest, shadow = 2.0 * u;
	// the shadow and the antialiasing go a little beyond the row
	const double reach = l->margin;
	for ( int n = 0; n < l->rows.count(); ++n ) {
		const Row &row = l->rows[n];
		double y = l->tops[n];
		if ( row.kind == 0 || y + row.height + reach < first )
			continue;
		if ( y - reach > first + count )
			break;
		double baseline = y + row.height * 0.7;
		if ( row.kind == 2 ) {
			// the two columns on each side of the middle, whatever the alignment
			const QColor color = row.color.isValid() ? row.color : l->spec.textColor;
			const double gap = l->column * row.height / (64 * u);
			drawCell( p, row.left, cx - gap - row.left.width, baseline, color, 0.75 * row.opacity, shadow );
			drawCell( p, row.right, cx + gap, baseline, color, row.opacity, shadow );
		}
		else if ( row.kind == 4 ) {
			const QColor color = row.color.isValid() ? row.color : l->spec.textColor;
			for ( int i = 0; i < row.words.count(); ++i )
				drawCell( p, row.words[i], cx - row.blockWidth / 2 + row.offsets[i], baseline, color, row.opacity, shadow );
		}
		else {
			const QColor color = row.color.isValid() ? row.color : (row.kind == 3 ? l->spec.accentColor : l->spec.textColor);
			double x = cx - row.left.width / 2;
			if ( row.align < 0 )
				x = cx - widest / 2;
			else if ( row.align > 0 )
				x = cx + widest / 2 - row.left.width;
			drawCell( p, row.left, x, baseline, color, row.opacity, shadow );
		}
	}
	p.end();
	return image;
}



QSharedPointer<const CreditsRoll> TitleRenderer::credits( const TitleSpec &spec, int width, int height, double sar )
{
	// drawing them takes a while, and the effects are often rebuilt
	static QMutex mutex;
	static QList< QPair< QString, QSharedPointer<const CreditsRoll> > > cache;

	if ( width < 1 || height < 1 )
		return QSharedPointer<const CreditsRoll>();
	if ( sar <= 0 )
		sar = 1;
	QString key = QString( "%1x%2 %3 %4 %5 %6 %7 %8|" ).arg( width ).arg( height ).arg( sar ).arg( spec.size ).arg( spec.xOffset )
		.arg( spec.textColor.rgba() ).arg( spec.accentColor.rgba() ).arg( spec.family ) + spec.credits;

	QMutexLocker ml( &mutex );
	for ( int i = 0; i < cache.count(); ++i ) {
		if ( cache[i].first == key )
			return cache[i].second;
	}
	QSharedPointer<const CreditsRoll> roll( drawCredits( spec, width, height, sar ) );
	cache.prepend( qMakePair( key, roll ) );
	while ( cache.count() > 4 )
		cache.removeLast();
	return roll;
}



double TitleRenderer::creditsTop( const TitleSpec &spec, const CreditsRoll &roll, int height, double time, double length )
{
	// the whole clip is used to go through the list
	double progress = qBound( 0.0, time / qMax( length, 0.1 ), 1.0 );
	return height - progress * (height + roll.total) - roll.margin + spec.yOffset / 100.0 * height;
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

	if ( spec.style == TitleSpec::CREDITS ) {
		// only used for still pictures, the effect moves the whole roll
		QSharedPointer<const CreditsRoll> roll = credits( spec, width, height, sar );
		if ( !roll )
			return QImage();
		int top = qRound( creditsTop( spec, *roll, height, time, length ) );
		layout = QRectF( roll->left, 0, roll->width, height );
		area = layout.toAlignedRect();
		return roll->draw( -top, height );
	}
	if ( spec.style == TitleSpec::SUBTITLES )
		return renderSubtitle( spec, width, height, sar, area, layout );
	if ( spec.style == TitleSpec::COUNTER )
		return renderCounter( spec, width, height, sar, time, length, area, layout );
	if ( spec.style == TitleSpec::TICKER )
		return renderTicker( spec, width, height, sar, time, length, area, layout );

	// laid out in square pixels, squeezed horizontally when drawn
	double w = width * sar, h = height;
	double u = h / 1080.0 * qMax( 1.0, spec.size ) / 100.0;
	double v = visibility( spec, time, length );
	double dx = spec.xOffset / 100.0 * w, dy = spec.yOffset / 100.0 * h;

	bool centered = spec.style == TitleSpec::CENTERED;
	// letters slowly drifting apart
	double drift = centered ? qMax( 0.0, time ) / qMax( length, 0.1 ) : 0;
	Line title = makeLine( spec.title, spec.family, (centered ? 130 : 62) * u, true, centered ? (6 + 18 * drift) * u : 0, spec.reveal );
	Line sub = makeLine( spec.subtitle, spec.family, (centered ? 48 : 42) * u, false, centered ? (3 + 5 * drift) * u : 0, spec.reveal );

	// where the flying letters come from depends on the text and on the seed: each title has its own, the same at each picture
	int seed = int( qHash( spec.title + QChar( '\n' ) + spec.subtitle + QChar( '\n' ) + QString::number( spec.seed ) ) & 0xfffff ) * 64;
	// letters, words or lines appearing in turn, title first
	bool revealed = spec.reveal != TitleSpec::WHOLE;
	int count = title.units.count() + sub.units.count();
	// each one fades in while the next ones start
	// (a flight lasts longer, so that several letters are on their way together)
	double fade = spec.reveal == TitleSpec::TYPEWRITER ? 1 : (spec.reveal == TitleSpec::LETTERS ? 4 : (spec.reveal == TitleSpec::FLYING ? 6 : (spec.reveal == TitleSpec::DECODE ? 5 : (spec.reveal == TitleSpec::OUTLINE ? 6 : (spec.reveal == TitleSpec::BOUNCE ? 5 : 1.5)))));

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
	// the letters come from the edges of the picture: while they fly, it is all drawn
	if ( ( spec.reveal == TitleSpec::FLYING || spec.reveal == TitleSpec::BOUNCE ) && v < 1.0 )
		area = QRect( 0, 0, width, height );
	if ( area.isEmpty() || v <= 0 )
		return QImage();

	QImage image( area.size(), QImage::Format_ARGB32_Premultiplied );
	image.fill( Qt::transparent );
	QPainter p( &image );
	p.setRenderHints( QPainter::Antialiasing );
	p.translate( -area.x(), -area.y() );
	p.scale( 1.0 / sar, 1.0 );

	// Draws one of the two lines, either with the animation of the style or
	// letter by letter. "moving" is the horizontal position during the former.
	auto text = [&]( const Line &line, bool second, double x, double baseline, double movedX, double movedY,
		const QColor &color, const QRectF &clip, double opacity, double shadowSize ) {
		if ( !revealed ) {
			drawLine( p, line, movedX, movedY, color, clip, opacity, shadowSize );
			return;
		}
		int first = second ? title.units.count() : 0;
		double position;
		if ( spec.reveal == TitleSpec::TYPEWRITER )
			position = v * count;
		else
			// each unit takes "fade" steps and the next one starts one step later
			position = v * (count - 1 + fade);
		for ( int i = 0; spec.reveal != TitleSpec::TYPEWRITER && i < line.units.count(); ++i ) {
			// how far this one is
			double done = (position - first - i) / fade;
			if ( done <= 0 )
				continue;
			Line single = line;
			single.units = QVector<Unit>() << line.units[i];
			drawUnits( p, single, x, baseline, color, shadowSize, spec.reveal, done, 0, QSizeF( w, h ), seed + first + i, spec.accentColor );
		}
		if ( spec.reveal == TitleSpec::TYPEWRITER )
			drawUnits( p, line, x, baseline, color, shadowSize, spec.reveal, position, first );
	};

	switch ( spec.style ) {
		case TitleSpec::BAR: {
			double top = bottom - textHeight;
			// the bar grows, then the lines slide out of it
			double grow = part( v, 0.0, 0.4 );
			p.fillRect( QRectF( left, top + textHeight * (1 - grow) / 2, bar, textHeight * grow ), spec.accentColor );
			double x = left + bar + pad;
			QRectF clip( left + bar, top - margin, w, textHeight + 2 * margin );
			double a = part( v, 0.3, 0.85 ), b = part( v, 0.45, 1.0 );
			double y1 = top + title.ascent, y2 = top + titleHeight + gap + sub.ascent;
			text( title, false, x, y1, x - (1 - a) * (title.width + pad), y1, spec.textColor, clip, a, shadow );
			text( sub, true, x, y2, x - (1 - b) * (sub.width + pad), y2, spec.textColor, clip, b, shadow );
			break;
		}
		case TitleSpec::BOX: {
			double top = bottom - titleHeight - subHeight - 2 * pad;
			double wipe = part( v, 0.0, 0.55 );
			QRectF first( left, top, (title.width + 2 * pad) * wipe, titleHeight + pad );
			p.fillRect( first, spec.accentColor );
			text( title, false, left + pad, top + pad / 2 + title.ascent, left + pad, top + pad / 2 + title.ascent, spec.textColor, first, part( v, 0.35, 0.8 ), 0 );
			if ( subHeight > 0 ) {
				double second_wipe = part( v, 0.35, 0.9 );
				QRectF second( left, first.bottom(), (sub.width + 2 * pad) * second_wipe, subHeight + pad );
				QColor dark( 20, 20, 24, 225 );
				p.fillRect( second, dark );
				text( sub, true, left + pad, second.top() + pad / 2 + sub.ascent, left + pad, second.top() + pad / 2 + sub.ascent, spec.textColor, second, part( v, 0.6, 1.0 ), 0 );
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
			text( title, false, left, titleBase, left, titleBase + (1 - a) * titleHeight, spec.textColor,
				QRectF( left - margin, line - titleHeight - gap - margin, w, titleHeight + gap + margin ), a, shadow );
			text( sub, true, left, line + gap + sub.ascent, left, line + gap + sub.ascent - (1 - b) * subHeight, spec.textColor,
				QRectF( left - margin, line + thickness, w, subHeight + gap + margin ), b, shadow );
			break;
		}
		default: {
			double top = h / 2 - textHeight / 2 + dy;
			double cx = w / 2 + dx;
			QRectF all( 0, 0, w, h );
			double x1 = cx - title.width / 2, y1 = top + title.ascent;
			double x2 = cx - sub.width / 2, y2 = top + titleHeight + gap + sub.ascent;
			text( title, false, x1, y1, x1, y1, spec.textColor, all, part( v, 0.0, 0.8 ), 1.4 * shadow );
			text( sub, true, x2, y2, x2, y2, spec.accentColor, all, part( v, 0.35, 1.0 ), shadow );
		}
	}
	p.end();

	return image;
}
