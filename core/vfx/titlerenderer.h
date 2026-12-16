#ifndef TITLERENDERER_H
#define TITLERENDERER_H

#include <QColor>
#include <QImage>
#include <QRect>
#include <memory>

#include <QSharedPointer>
#include <QString>



// What the rolling credits and the subtitles show. Distances are given for a 1080 lines image.
class TitleSpec
{
public:
	TitleSpec();

	QString family;
	// the accent color is the one of the headings of the credits, and the background of the subtitles
	QColor textColor, accentColor;
	double size;                  // percent
	double xOffset, yOffset;      // percent of the image
	// credits: one line per row, "role : name", "# heading"
	QString credits;
	// subtitles: what is shown at the moment
	QString caption;
};



// The whole rolling credits, laid out once: playing them moves a window over them, and only the part
// which is shown is drawn, so that their length is not limited by a memory of the size of all of them.
struct CreditsRoll {
	CreditsRoll() : width( 0 ), height( 0 ), left( 0 ), margin( 0 ), total( 0 ) {}
	// Rows of the roll (they can be above or under it), premultiplied, "width" pixels wide.
	QImage draw( int first, int count ) const;
	// all of it in one image, for the tests: it can be very big
	QImage all() const { return draw( 0, height ); }

	int width, height;  // of the whole roll, in pixels
	double left;        // where it goes, in pixels
	double margin;      // empty rows above and below the text
	double total;       // height of the text

	// what is needed to draw it
	std::shared_ptr<const void> layout;
};



// Draws a title at a given time of its life. Reentrant: used by the effect in
// the composer thread and by the interface for the thumbnails.
class TitleRenderer
{
public:
	// The credits at a time, as a still picture (the effect moves the whole roll): the image to put over the frame, premultiplied, at
	// "area". "layout" is the room taken by the credits. time and length are in seconds, sar is the pixel aspect ratio.
	static QImage renderCredits( const TitleSpec &spec, int width, int height, double sar,
		double time, double length, QRect &area, QRectF &layout );
	// The caption, centered at the bottom, long lines being broken, on its background.
	static QImage renderSubtitle( const TitleSpec &spec, int width, int height, double sar, QRect &area, QRectF &layout );

	// null if there is nothing to show. The last ones are kept.
	static QSharedPointer<const CreditsRoll> credits( const TitleSpec &spec, int width, int height, double sar );
	// where the top of the image is at a given time
	static double creditsTop( const TitleSpec &spec, const CreditsRoll &roll, int height, double time, double length );

};

#endif //TITLERENDERER_H
