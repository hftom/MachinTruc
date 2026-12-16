#ifndef GLSHAPE_H
#define GLSHAPE_H

#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QPointF>
#include <QTransform>

#include "vfx/glfilter.h"



// Everything which makes the picture of a shape. Sizes are in units of a 1080 pixels high picture.
class ShapeSpec
{
public:
	enum Shape { RECTANGLE, ROUNDED, ELLIPSE, TRIANGLE, DIAMOND, ARROW, STAR, SHAPECOUNT };
	enum Fill { SOLID, VERTICAL, HORIZONTAL };
	enum Align { LEFT, CENTER, RIGHT };

	ShapeSpec();

	int shape;
	// of the smaller side, for the rounded rectangle
	double radius;
	// of the picture, before the rotation
	double width, height;
	// degrees, positive ones turn counterclockwise
	double rotation;
	// what the pop animation multiplies the size by
	double zoom;
	int fill;
	QColor fillColor, fillColor2;
	double border;
	QColor borderColor;
	double shadow;

	QString text;
	QString family;
	bool bold;
	QColor textColor;
	// of the height of the shape
	double textSize;
	int align;
	// how far the text has gone, when it scrolls; negative for a text which stays
	double scrolled;
	bool repeat;
};



// The picture of a shape, premultiplied, drawn pixel for pixel
class ShapeRenderer
{
public:
	// the path of the shape in its own space (display units, centered), before the rotation
	static QPainterPath path( const ShapeSpec &spec, double w, double h );
	// where the picture goes: its top left corner from the center of the shape, in pixels of the frame
	static QRect bounds( const ShapeSpec &spec, int width, int height, double sar );
	static QImage render( const ShapeSpec &spec, int width, int height, double sar );

private:
	static QTransform transform( const ShapeSpec &spec, double sar );
	static void sizes( const ShapeSpec &spec, int width, int height, double sar, double &w, double &h );
};



// An object to put over the picture: a shape with a fill, a border, a shadow, and a text which stays or scrolls.
// It is moved, stretched and turned on the picture.
class GLShape : public GLFilter
{
	Q_OBJECT
public:
	GLShape( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	virtual void ovdUpdate( QString type, QVariant val );

	QList<Effect*> getMovitEffects();

private:
	Parameter *shape, *radius, *width, *height, *xOffset, *yOffset, *rotation;
	Parameter *fillMode, *fillColor, *fillColor2, *borderSize, *borderColor, *shadow, *opacity;
	Parameter *text, *font, *bold, *textColor, *textSize, *align, *scroll, *scrollSpeed, *scrollRepeat;
	Parameter *animation, *inDuration, *outDuration;
	QVariant ovdOffset, ovdStretch;
};

#endif //GLSHAPE_H
