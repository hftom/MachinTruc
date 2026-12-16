#ifndef OVERLAYTEXT_H
#define OVERLAYTEXT_H

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSharedPointer>
#include <QString>

#include "vfx/glfilter.h"
#include "vfx/overlayanim.h"



// Everything which makes the picture of a text object. Sizes are in units of the height of the picture.
class TextSpec
{
public:
	enum Align { LEFT, CENTER, RIGHT };
	enum Content { PLAIN, COUNTER };

	TextSpec();

	QString text, family;
	bool bold, italic;
	QColor color, accent;
	// of the height of the picture
	double size;
	int align;
	// what the place of the object is the place of: its center, or its left or right edge (with the Align values)
	int edge;
	// between the letters, and how much more it is at the end of the clip: in percents of the size
	double spacing, drift;
	// in units of a picture of 1080 lines
	double shadow, outline;
	QColor outlineColor;

	// how the letters appear, and the variation of those which fly or change
	int reveal, seed;

	int content;
	// the counter: the number goes from "countFrom" to "countTo", "value" is where it is
	double countFrom, countTo, value;
	int decimals;

	// a text going by in a window, "scrolled" being the distance it has gone; negative for a text which stays
	bool scroll;
	double scrolled;
	bool repeat;
	QString separator;
	// of the width of the picture
	double window;

	// the box around the text: a shape, which is the size of the text and of the room around it, or larger
	int boxShape;
	double radius;
	// the pointer of the bubble: see ShapeSpec
	double tipX, tipY, tipWidth;
	QColor boxColor, borderColor;
	double border, boxShadow;
	// around the text, in percents of its size
	double padding;
	// of the picture
	double minWidth, minHeight;

	// degrees, positive ones turn counterclockwise
	double rotation;
	// what the pop animation multiplies the size by
	double zoom;
};



// The picture of a text object, premultiplied, drawn pixel for pixel
class TextRenderer
{
public:
	// "reveal" goes from 0 to 1 while the letters appear, "progress" is the part of the clip which is gone, "anchor" is the place of
	// the center of the object in the picture. "area" is where the picture goes and "layout" the room taken by the box (the text and
	// the room around it), both in pixels from the anchor.
	static QImage render( const TextSpec &spec, int width, int height, double sar, double reveal, double progress,
		const QPointF &anchor, QRect &area, QRectF &layout, QSizeF *boxSize = NULL );

	// the number a counter shows, slowing down as it gets there
	static double counterValue( const TextSpec &spec, double time, double duration );
};



// A text to put over the picture, with a box if wanted, which appears letter by letter or as a whole, stays or scrolls, counts.
// Put on a clip with other objects, it makes titles, labels and tickers.
class GLOverlayText : public GLFilter
{
	Q_OBJECT
public:
	GLOverlayText( QString id, QString name );

	// what the timeline shows for the clip
	QString labelText();

	// The text effect of the first versions of the program, which had its settings in one string: the same text as this effect, as
	// close as can be.
	static QSharedPointer<Filter> fromLegacyText( Filter *old );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	virtual void ovdUpdate( QString type, QVariant val );

	QList<Effect*> getMovitEffects();
	bool paintPreview( QPainter &painter, double pts, int width, int height, QRect &drawn );

private:
	// what is shown at a moment: the picture of the text and of its box, cut by the animation, and where it goes
	struct Picture {
		TextSpec spec;
		int kind;
		OverlayAnimation::State st;
		QString key;
		QPointF anchor, where;
		// how far the object is from the anchor, for the edge
		QPointF shift;
		double opacity;
		double xof, yof;
	};
	Picture prepare( double pts, int W, int H, double sar, double fps );
	QImage pictureOf( const Picture &pic );

	Parameter *text, *font, *bold, *italic, *size, *textColor, *accentColor, *align, *edge, *spacing, *drift;
	Parameter *shadow, *outline, *outlineColor;
	Parameter *xOffset, *yOffset, *rotation, *opacity;
	Parameter *reveal, *seed;
	Parameter *content, *countFrom, *countTo, *decimals, *countDuration;
	Parameter *motion, *scrollSpeed, *scrollRepeat, *separator, *window;
	Parameter *boxShape, *radius, *tipX, *tipY, *tipWidth, *boxColor, *borderSize, *borderColor, *boxShadow, *padding, *minWidth, *minHeight;
	Parameter *animation, *inDuration, *outDuration, *delay;
	QVariant ovdOffset, ovdTip;

	// what was drawn at the last picture, the animations cut it
	QImage full;
	QString fullKey;
	QRect fullArea;
	QRectF fullLayout;
	// of the box before the turn, in units of the picture seen square
	QSizeF fullBox;
	QPointF fullShift;
};

#endif //OVERLAYTEXT_H
