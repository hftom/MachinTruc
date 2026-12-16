#ifndef GLSHAPE_H
#define GLSHAPE_H

#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QPointF>
#include <QTransform>

#include "vfx/glfilter.h"
#include "vfx/overlayanim.h"



// Everything which makes the picture of a shape. Sizes are in units of a 1080 pixels high picture.
class ShapeSpec
{
public:
	enum Shape { RECTANGLE, ROUNDED, ELLIPSE, TRIANGLE, DIAMOND, ARROW, STAR, BUBBLE, SHAPECOUNT };
	enum Fill { SOLID, VERTICAL, HORIZONTAL };

	ShapeSpec();

	int shape;
	// of the smaller side, for the rounded rectangle and the bubble
	double radius;
	// the bubble: where its pointer goes, in percents of the width and of the height from the center, and how wide its base is, in
	// percents of the smaller side
	double tipX, tipY, tipWidth;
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
};



// The picture of a shape, premultiplied, drawn pixel for pixel
class ShapeRenderer
{
public:
	// the path of the shape in its own space (display units, centered), before the rotation
	static QPainterPath path( const ShapeSpec &spec, double w, double h );
	// where the picture goes: its top left corner from the center of the shape, in pixels of the frame
	static QRect bounds( const ShapeSpec &spec, int width, int height, double sar );
	// the rectangle of the body of the shape, without the pointer of the bubble: from the center, in pixels of the frame
	static QRectF body( const ShapeSpec &spec, int width, int height, double sar );
	static QImage render( const ShapeSpec &spec, int width, int height, double sar );
	// the shape turned, then back to the pixels of the picture
	static QTransform transform( const ShapeSpec &spec, double sar );
	// the part of the width of a shape the text may use
	static double textRoom( int shape );

private:
	static void sizes( const ShapeSpec &spec, int width, int height, double sar, double &w, double &h );
};



// An object to put over the picture: a shape with a fill, a border and a shadow, which appears and leaves in the ways of the
// other objects. It is moved, stretched and turned on the picture.
class GLShape : public GLFilter
{
	Q_OBJECT
public:
	GLShape( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	virtual void ovdUpdate( QString type, QVariant val );

	QList<Effect*> getMovitEffects();
	bool paintPreview( QPainter &painter, double pts, int width, int height, QRect &drawn );

private:
	// what is shown at a moment: the picture of the shape, cut by the animation, and where it goes
	struct Picture {
		ShapeSpec spec;
		int kind;
		OverlayAnimation::State st;
		QString key;
		QPointF where;
		double opacity;
		double xof, yof;
	};
	Picture prepare( double pts, int W, int H, double sar );
	QImage pictureOf( const Picture &pic );

	Parameter *shape, *radius, *tipX, *tipY, *tipWidth, *width, *height, *xOffset, *yOffset, *rotation;
	Parameter *fillMode, *fillColor, *fillColor2, *borderSize, *borderColor, *shadow, *opacity;
	Parameter *animation, *inDuration, *outDuration, *delay;
	QVariant ovdOffset, ovdStretch, ovdTip;

	// what was drawn at the last picture, the animations cut it
	QImage full;
	QString fullKey;
	QRect fullArea, fullBody;
};

#endif //GLSHAPE_H
