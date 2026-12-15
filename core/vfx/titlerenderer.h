#ifndef TITLERENDERER_H
#define TITLERENDERER_H

#include <QColor>
#include <QImage>
#include <QRect>
#include <memory>

#include <QSharedPointer>
#include <QString>



// What a title shows. Distances are given for a 1080 lines image.
class TitleSpec
{
public:
	enum Style{ BAR, BOX, UNDERLINE, CENTERED, CREDITS, SUBTITLES, TICKER, COUNTER, STYLECOUNT };
	// how the letters of the first four styles appear
	enum Reveal{ WHOLE, TYPEWRITER, LETTERS, WORDS, LINES, FLYING, DECODE, OUTLINE, BOUNCE };
	// ready made titles, in the order of the titles tab
	enum Preset{ PRESETBAR, PRESETBOX, PRESETUNDERLINE, PRESETCENTERED, PRESETTYPEWRITER, PRESETFLYING, PRESETDECODE, PRESETOUTLINE, PRESETBOUNCE, PRESETTICKER, PRESETCOUNTER, PRESETCREDITS, PRESETSUBTITLES, PRESETCOUNT };

	TitleSpec();
	// the settings of a ready made title
	static TitleSpec preset( int number );

	int style;
	QString title, subtitle, family;
	QColor textColor, accentColor;
	double size;                  // percent
	double xOffset, yOffset;      // percent of the image
	double inDuration, outDuration;  // seconds
	int reveal;
	// which way the flying letters come from, for titles with the same text
	int seed;
	// credits: one line per row, "role : name", "# heading"
	QString credits;
	// subtitles: what is shown at the moment
	QString caption;
	// ticker: speed in percent of the usual one, and whether the text goes by again and again
	double tickerSpeed;
	bool tickerRepeat;
	// counter: from, to, digits after the point, seconds the count takes (the title holds the "#" which is replaced by the number)
	double counterFrom, counterTo;
	int counterDecimals;
	double counterDuration;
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
	// Returns the image to put over the frame, premultiplied, at "area".
	// "layout" is the room taken by the title once fully shown.
	// time and length are in seconds, sar is the pixel aspect ratio.
	static QImage render( const TitleSpec &spec, int width, int height, double sar,
		double time, double length, QRect &area, QRectF &layout );

	// null if there is nothing to show. The last ones are kept.
	static QSharedPointer<const CreditsRoll> credits( const TitleSpec &spec, int width, int height, double sar );
	// where the top of the image is at a given time
	static double creditsTop( const TitleSpec &spec, const CreditsRoll &roll, int height, double time, double length );

	// what changes the picture over time, to avoid drawing the same one again
	// the number the counter shows at a moment, and the text around it
	static double counterValue( const TitleSpec &spec, double time );
	static QString counterText( const TitleSpec &spec, double value );
	static double state( const TitleSpec &spec, double time, double length );
};

#endif //TITLERENDERER_H
