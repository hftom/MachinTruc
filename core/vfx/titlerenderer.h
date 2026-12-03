#ifndef TITLERENDERER_H
#define TITLERENDERER_H

#include <QColor>
#include <QImage>
#include <QRect>
#include <QString>



// What a title shows. Distances are given for a 1080 lines image.
class TitleSpec
{
public:
	enum Style{ BAR, BOX, UNDERLINE, CENTERED, STYLECOUNT };

	TitleSpec();
	// the default texts and colors of a style
	static TitleSpec preset( int style );

	int style;
	QString title, subtitle, family;
	QColor textColor, accentColor;
	double size;                  // percent
	double xOffset, yOffset;      // percent of the image
	double inDuration, outDuration;  // seconds
};



// Draws a title at a given time of its life. Reentrant: used by the effect in
// the composer thread and by the interface for the thumbnails.
class TitleRenderer
{
public:
	// Returns the image to put over the frame, with straight alpha, at "area".
	// "layout" is the room taken by the title once fully shown.
	// time and length are in seconds, sar is the pixel aspect ratio.
	static QImage render( const TitleSpec &spec, int width, int height, double sar,
		double time, double length, QRect &area, QRectF &layout );

	// what changes the picture over time, to avoid drawing the same one again
	static double state( const TitleSpec &spec, double time, double length );
};

#endif //TITLERENDERER_H
