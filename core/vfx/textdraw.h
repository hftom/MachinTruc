#ifndef TEXTDRAW_H
#define TEXTDRAW_H

#include <QColor>
#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>



// What the titles and the text objects share: a line of text made of parts which can appear one after the other, and the
// ways to draw them.
namespace TextDraw {

// how the letters appear
enum Reveal{ WHOLE, TYPEWRITER, LETTERS, WORDS, LINES, FLYING, DECODE, OUTLINE, BOUNCE, REVEALCOUNT };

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

// a line drawn around the letters
struct Outline {
	Outline( double w = 0, const QColor &c = QColor() ) : width( w ), color( c ) {}
	double width;
	QColor color;
};

QFont makeFont( const QString &family, double pixels, bool bold, double spacing, bool italic = false );
Line makeLine( const QString &text, const QString &family, double pixels, bool bold, double spacing, int reveal = WHOLE, bool italic = false );
void fillWithShadow( QPainter &p, const QPainterPath &path, const QColor &color, double shadow, const Outline *outline = NULL );
// Text drawn only where it is inside the clip rectangle. A shadow, when it has no background of its own, keeps it readable on bright images.
void drawLine( QPainter &p, const Line &line, double x, double baseline, const QColor &color, const QRectF &clip, double opacity,
	double shadow = 0, const Outline *outline = NULL );
// a number between 0 and 1 which belongs to a letter and a use, always the same ones
double chance( int rank, int use );
// The letters, words or lines appearing one after the other. "progress" counts them from the first one of the text, "first" is the
// rank of the first one of this line. The flying letters need the size of the picture (in square pixels), the rank of the letter
// and where the origin of what is drawn is in the picture.
void drawUnits( QPainter &p, const Line &line, double x, double baseline, const QColor &color, double shadow,
	int reveal, double progress, int first, const QSizeF &frame = QSizeF(), int rank = 0, const QColor &accent = QColor(),
	const QPointF &origin = QPointF(), const Outline *outline = NULL );

}

#endif //TEXTDRAW_H
