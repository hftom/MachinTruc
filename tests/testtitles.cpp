#include <QImage>
#include <QRegularExpression>
#include <QPainter>

#include "vfx/titlerenderer.h"
#include "vfx/subtitles.h"

#include "testtitles.h"



static const int W = 640, H = 360;

// the title alone, on a transparent image of the size of the video
static QImage draw( const TitleSpec &spec, double time, double length )
{
	QRect area;
	QRectF layout;
	QImage title = TitleRenderer::render( spec, W, H, 1.0, time, length, area, layout );
	QImage image( W, H, QImage::Format_ARGB32_Premultiplied );
	image.fill( Qt::transparent );
	QPainter painter( &image );
	painter.drawImage( area.topLeft(), title );
	return image;
}

static int drawnPixels( const QImage &image )
{
	int n = 0;
	for ( int y = 0; y < image.height(); ++y ) {
		for ( int x = 0; x < image.width(); ++x )
			n += qAlpha( image.pixel( x, y ) ) > 8;
	}
	return n;
}

static TitleSpec preset( int number )
{
	TitleSpec spec = TitleSpec::preset( number );
	if ( number == TitleSpec::PRESETSUBTITLES )
		spec.caption = "A subtitle";
	return spec;
}



void TestTitles::everyPresetShowsUp()
{
	for ( int i = 0; i < TitleSpec::PRESETCOUNT; ++i ) {
		int n = drawnPixels( draw( preset( i ), 5.0, 10.0 ) );
		QVERIFY2( n > 100, qPrintable( QString( "preset %1: %2 pixels" ).arg( i ).arg( n ) ) );
	}
}



void TestTitles::revealsEndOnTheFullTitle()
{
	for ( int reveal = TitleSpec::TYPEWRITER; reveal <= TitleSpec::BOUNCE; ++reveal ) {
		TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETUNDERLINE );
		spec.inDuration = 1.0;
		spec.reveal = TitleSpec::WHOLE;
		QImage full = draw( spec, 2.5, 5.0 );
		spec.reveal = reveal;
		QString which = QString( "reveal %1" ).arg( reveal );
		QVERIFY2( drawnPixels( draw( spec, 0.0, 5.0 ) ) < drawnPixels( full ) / 10, qPrintable( which ) );
		QImage end = draw( spec, 2.5, 5.0 );
		int different = 0;
		for ( int y = 0; y < H; ++y ) {
			for ( int x = 0; x < W; ++x )
				different += qAbs( qAlpha( end.pixel( x, y ) ) - qAlpha( full.pixel( x, y ) ) ) > 60;
		}
		// letters drawn one by one may differ by their antialiasing
		QVERIFY2( different < drawnPixels( full ) / 50, qPrintable( which ) );
	}
}



void TestTitles::typewriterCompletesOnTheLastFrame()
{
	// times are rounded: the end of the appearance, on a frame, may come out a
	// hair short, and must still show the last letter
	// on a style which does not move once shown
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETUNDERLINE );
	spec.reveal = TitleSpec::TYPEWRITER;
	spec.inDuration = 1.2;
	QCOMPARE( draw( spec, 1.2 - 1e-7, 5.0 ), draw( spec, 2.5, 5.0 ) );
}



static QRect drawnBounds( const QImage &image )
{
	QRect r;
	for ( int y = 0; y < image.height(); ++y ) {
		for ( int x = 0; x < image.width(); ++x ) {
			if ( qAlpha( image.pixel( x, y ) ) > 8 )
				r |= QRect( x, y, 1, 1 );
		}
	}
	return r;
}



void TestTitles::flyingLettersComeFromTheEdges()
{
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETFLYING );
	QCOMPARE( spec.reveal, (int)TitleSpec::FLYING );
	QImage full = draw( spec, 2.5, 5.0 );
	QRect place = drawnBounds( full );
	QVERIFY( !place.isEmpty() );
	// nothing at the start, and the letters on their way are outside of where they end
	QCOMPARE( drawnPixels( draw( spec, 0.0, 5.0 ) ), 0 );
	bool outside = false;
	for ( double t = 0.2; t < 2.0; t += 0.1 ) {
		QRect now = drawnBounds( draw( spec, t, 5.0 ) );
		outside = outside || ( !now.isEmpty() && !place.contains( now ) );
	}
	QVERIFY( outside );
	// at the beginning a letter is still far from its place
	QRect first = drawnBounds( draw( spec, 0.05, 5.0 ) );
	QVERIFY( !first.isEmpty() );
	QVERIFY( !place.adjusted( -W / 8, -H / 8, W / 8, H / 8 ).contains( first ) );
	// another text does not begin with the same letter from the same place
	TitleSpec other = spec;
	other.title = "OTHER";
	QVERIFY( drawnBounds( draw( other, 0.05, 5.0 ) ) != first );
	// and the same text with another seed
	other = spec;
	other.seed = 1;
	QVERIFY( drawnBounds( draw( other, 0.05, 5.0 ) ) != first );
	// the same moment is the same picture, and the end is the title
	QCOMPARE( draw( spec, 0.9, 5.0 ), draw( spec, 0.9, 5.0 ) );
	// (on a style which does not move once shown)
	TitleSpec still = TitleSpec::preset( TitleSpec::PRESETUNDERLINE );
	still.reveal = TitleSpec::FLYING;
	QCOMPARE( draw( still, still.inDuration - 1e-7, 5.0 ), draw( still, 2.5, 5.0 ) );
	// and they leave the same way
	QVERIFY( !drawnBounds( draw( spec, 5.0 - 0.4 * spec.outDuration, 5.0 ) ).isEmpty() );
	QCOMPARE( drawnPixels( draw( spec, 5.0, 5.0 ) ), 0 );
}



// the letters are taken for others, in the color of the accent, before being themselves
void TestTitles::decodingShowsOtherLettersFirst()
{
	// it is one of the ready made titles
	QCOMPARE( TitleSpec::preset( TitleSpec::PRESETDECODE ).reveal, (int)TitleSpec::DECODE );
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETUNDERLINE );
	spec.title = "DECODING";
	spec.subtitle = "";
	spec.inDuration = 2.0;
	spec.accentColor = QColor( 255, 0, 0 );
	spec.textColor = QColor( 255, 255, 255 );
	spec.reveal = TitleSpec::WHOLE;
	QImage full = draw( spec, 3.0, 6.0 );
	QRect place = drawnBounds( full );
	spec.reveal = TitleSpec::DECODE;
	// red letters, apart from the line under the title, which is all of the accent color but low
	auto redLetters = [&]( const QImage &image ) {
		int n = 0;
		for ( int y = 0; y < place.top() + place.height() * 3 / 4; ++y )
			for ( int x = 0; x < W; ++x ) {
				QRgb c = image.pixel( x, y );
				n += qAlpha( c ) > 100 && qRed( c ) > 150 && qGreen( c ) < 90;
			}
		return n;
	};
	QImage mid = draw( spec, 0.8, 6.0 );
	QVERIFY( redLetters( mid ) > 50 );
	// they change while the title is coming, and they stay where the letters will be
	QVERIFY( draw( spec, 0.85, 6.0 ) != mid );
	QCOMPARE( draw( spec, 0.8, 6.0 ), mid );
	QVERIFY( place.adjusted( -W / 20, -H / 20, W / 20, H / 20 ).contains( drawnBounds( mid ) ) );
	// the title is there at the end, with none of them
	QCOMPARE( redLetters( draw( spec, 3.0, 6.0 ) ), 0 );
}



// the outline of the letters is drawn, in the color of the accent, then they are filled
void TestTitles::outlineIsDrawnThenFilled()
{
	QCOMPARE( TitleSpec::preset( TitleSpec::PRESETOUTLINE ).reveal, (int)TitleSpec::OUTLINE );
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETUNDERLINE );
	spec.title = "OUTLINE";
	spec.subtitle = "";
	spec.inDuration = 2.0;
	spec.accentColor = QColor( 255, 0, 0 );
	spec.textColor = QColor( 255, 255, 255 );
	spec.reveal = TitleSpec::WHOLE;
	QRect place = drawnBounds( draw( spec, 3.0, 6.0 ) );
	spec.reveal = TitleSpec::OUTLINE;
	// red above the line of the underline, and white inside the letters
	auto count = [&]( const QImage &image, bool red ) {
		int n = 0;
		for ( int y = 0; y < place.top() + place.height() * 3 / 4; ++y )
			for ( int x = 0; x < W; ++x ) {
				QRgb c = image.pixel( x, y );
				n += red ? ( qAlpha( c ) > 100 && qRed( c ) > 150 && qGreen( c ) < 90 )
					: ( qAlpha( c ) > 200 && qGreen( c ) > 200 && qBlue( c ) > 200 );
			}
		return n;
	};
	// at the start of a letter: only a thread
	QImage early = draw( spec, 0.6, 6.0 );
	QVERIFY( count( early, true ) > 20 );
	// the thread is shorter than the outline of the letter
	QImage later = draw( spec, 1.0, 6.0 );
	QVERIFY( count( later, true ) > count( early, true ) );
	QVERIFY( count( later, false ) > 0 );
	QCOMPARE( draw( spec, 1.0, 6.0 ), later );
	QVERIFY( place.adjusted( -W / 20, -H / 20, W / 20, H / 20 ).contains( drawnBounds( later ) ) );
	// at the end: the title, with no thread
	QCOMPARE( count( draw( spec, 3.0, 6.0 ), true ), 0 );
	QVERIFY( count( draw( spec, 3.0, 6.0 ), false ) > 100 );
}



// the letters fall from above their place and bounce on it
void TestTitles::lettersBounceOnTheirPlace()
{
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETBOUNCE );
	QCOMPARE( spec.reveal, (int)TitleSpec::BOUNCE );
	QRect place = drawnBounds( draw( spec, 3.0, 6.0 ) );
	QVERIFY( !place.isEmpty() );
	QCOMPARE( drawnPixels( draw( spec, 0.0, 6.0 ) ), 0 );
	// a letter is above its place while it falls, and none goes below it
	bool above = false;
	for ( double t = 0.05; t < 2.0; t += 0.03 ) {
		QRect r = drawnBounds( draw( spec, t, 6.0 ) );
		if ( r.isEmpty() )
			continue;
		above = above || r.top() < place.top() - place.height() / 2;
		QVERIFY( r.bottom() <= place.bottom() + 3 );
	}
	QVERIFY( above );
	// and they leave the same way
	QCOMPARE( drawnPixels( draw( spec, 6.0, 6.0 ) ), 0 );
}



// a bar across the picture, with a text which goes by from the right to the left
void TestTitles::tickerGoesBy()
{
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETTICKER );
	QCOMPARE( spec.style, (int)TitleSpec::TICKER );
	spec.title = "ONE TWO THREE FOUR FIVE";
	spec.subtitle = "NEWS";
	spec.accentColor = QColor( 200, 0, 0 );
	spec.textColor = QColor( 255, 255, 255 );
	// the bar is across the picture, and the text is in it
	QImage a = draw( spec, 3.0, 10.0 );
	QRect bar = drawnBounds( a );
	QVERIFY( bar.width() >= W - 4 );
	QVERIFY( bar.height() < H / 6 );
	auto whiteColumns = [&]( const QImage &image ) {
		QList<int> columns;
		// on the right of the label
		for ( int x = W / 4; x < W; ++x ) {
			for ( int y = bar.top(); y <= bar.bottom(); ++y ) {
				QRgb c = image.pixel( x, y );
				if ( qAlpha( c ) > 200 && qRed( c ) > 200 && qGreen( c ) > 200 && qBlue( c ) > 200 ) {
					columns << x;
					break;
				}
			}
		}
		return columns;
	};
	QList<int> before = whiteColumns( a );
	QVERIFY( before.count() > 30 );
	// the label is red, at the left end
	QRgb label = a.pixel( 2, bar.center().y() );
	QVERIFY( qRed( label ) > 150 && qGreen( label ) < 60 );
	// later the same text is further to the left
	QList<int> after = whiteColumns( draw( spec, 3.5, 10.0 ) );
	QVERIFY( !after.isEmpty() );
	QVERIFY( after.first() < before.first() );
	// it comes in from the right edge, and the same moment is the same picture
	QList<int> start = whiteColumns( draw( spec, 1.0, 10.0 ) );
	QVERIFY( start.isEmpty() || start.first() > W / 2 );
	QVERIFY( !whiteColumns( draw( spec, 2.0, 10.0 ) ).isEmpty() );
	QCOMPARE( draw( spec, 3.5, 10.0 ), draw( spec, 3.5, 10.0 ) );
	// it goes on for as long as the clip lasts, and the bar leaves at the end
	QVERIFY( whiteColumns( draw( spec, 8.0, 10.0 ) ).count() > 30 );
	QCOMPARE( drawnPixels( draw( spec, 10.0, 10.0 ) ), 0 );
	QCOMPARE( drawnPixels( draw( spec, 0.0, 10.0 ) ), 0 );
	// twice as fast: twice as far at the same moment
	TitleSpec fast = spec;
	fast.tickerSpeed = 200;
	QList<int> slow = whiteColumns( draw( spec, 2.0, 10.0 ) );
	QList<int> quick = whiteColumns( draw( fast, 1.0, 10.0 ) );
	QVERIFY( !slow.isEmpty() && !quick.isEmpty() );
	QVERIFY( qAbs( slow.first() - quick.first() ) <= 2 );
	// once: it goes by, then the bar stays empty, where it would go on if it repeated
	TitleSpec once = spec;
	once.tickerRepeat = false;
	QVERIFY( !whiteColumns( draw( once, 3.0, 20.0 ) ).isEmpty() );
	QVERIFY( whiteColumns( draw( once, 19.0, 20.0 ) ).isEmpty() );
	QVERIFY( !whiteColumns( draw( spec, 19.0, 20.0 ) ).isEmpty() );
	QVERIFY( drawnPixels( draw( once, 19.0, 20.0 ) ) > 100 );
	// and no separating dot after the text, which is not followed by another: at the moment the text
	// has gone by in the middle of the bar, there is nothing but the bar
	auto accentOutsideLabel = [&]( const QImage &image ) {
		int n = 0;
		for ( int y = bar.top(); y <= bar.bottom(); ++y )
			for ( int x = W / 4; x < W; ++x ) {
				QRgb c = image.pixel( x, y );
				n += qAlpha( c ) > 200 && qRed( c ) > 150 && qGreen( c ) < 60;
			}
		return n;
	};
	// (the line along the top of the bar is of the accent color too: it is the same in both)
	QVERIFY( accentOutsideLabel( draw( spec, 19.0, 20.0 ) ) > accentOutsideLabel( draw( once, 19.0, 20.0 ) ) );
	QVERIFY( accentOutsideLabel( draw( once, 3.0, 20.0 ) ) == accentOutsideLabel( draw( once, 19.0, 20.0 ) ) );
	// without a text there is no bar
	spec.title = "";
	QCOMPARE( drawnPixels( draw( spec, 3.0, 10.0 ) ), 0 );
}



// a number which counts from a value to another, and stays on the last one
void TestTitles::counterCounts()
{
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETCOUNTER );
	QCOMPARE( spec.style, (int)TitleSpec::COUNTER );
	spec.counterFrom = 0;
	spec.counterTo = 12500;
	spec.counterDuration = 2.0;
	spec.inDuration = 0.2;
	// the values: from the first to the last, and it stays there
	QCOMPARE( TitleRenderer::counterValue( spec, 0.0 ), 0.0 );
	QCOMPARE( TitleRenderer::counterValue( spec, 2.0 ), 12500.0 );
	QCOMPARE( TitleRenderer::counterValue( spec, 9.0 ), 12500.0 );
	double middle = TitleRenderer::counterValue( spec, 1.0 );
	QVERIFY( middle > 6250 && middle < 12500 );
	// the text around the number
	spec.title = "# EUR";
	QVERIFY( TitleRenderer::counterText( spec, 42 ).endsWith( " EUR" ) );
	spec.title = "+#%";
	QVERIFY( TitleRenderer::counterText( spec, 42 ).startsWith( "+42" ) );
	spec.title = "km";
	QVERIFY( TitleRenderer::counterText( spec, 42 ).startsWith( "42 km" ) );
	spec.title = "#";
	spec.counterDecimals = 2;
	QVERIFY( TitleRenderer::counterText( spec, 42 ).contains( QRegularExpression( "42[.,]00" ) ) );
	spec.counterDecimals = 0;

	// the picture changes while it counts, and not once it has finished
	QImage early = draw( spec, 0.6, 10.0 ), later = draw( spec, 1.2, 10.0 );
	QVERIFY( early != later );
	QCOMPARE( draw( spec, 2.0, 10.0 ), draw( spec, 5.0, 10.0 ) );
	QCOMPARE( draw( spec, 1.2, 10.0 ), later );
	// the number grows on its left: its right end does not move, it takes more room later
	QRect a = drawnBounds( draw( spec, 0.6, 10.0 ) ), b = drawnBounds( draw( spec, 5.0, 10.0 ) );
	QVERIFY( b.width() > a.width() );
	QVERIFY( qAbs( a.right() - b.right() ) <= 3 );
	// the label is there, and the title leaves at the end
	QVERIFY( drawnPixels( draw( spec, 5.0, 10.0 ) ) > 500 );
	QCOMPARE( drawnPixels( draw( spec, 10.0, 10.0 ) ), 0 );
	QCOMPARE( drawnPixels( draw( spec, 0.0, 10.0 ) ), 0 );
	// counting down starts on the widest
	TitleSpec down = spec;
	down.counterFrom = 12500;
	down.counterTo = 3;
	QVERIFY( drawnBounds( draw( down, 0.6, 10.0 ) ).width() > drawnBounds( draw( down, 5.0, 10.0 ) ).width() );
	QVERIFY( qAbs( drawnBounds( draw( down, 0.6, 10.0 ) ).right() - drawnBounds( draw( down, 5.0, 10.0 ) ).right() ) <= 3 );
}



void TestTitles::creditsRollInAndOut()
{
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETCREDITS );
	QSharedPointer<const CreditsRoll> roll = TitleRenderer::credits( spec, W, H, 1.0 );
	QVERIFY( !roll.isNull() );
	// below the image at the start, above at the end, and always going up
	double previous = TitleRenderer::creditsTop( spec, *roll, H, 0, 20 );
	QVERIFY( previous + roll->margin >= H );
	for ( int i = 1; i <= 500; ++i ) {
		double top = TitleRenderer::creditsTop( spec, *roll, H, i * 20.0 / 500, 20 );
		QVERIFY( top <= previous );
		previous = top;
	}
	QVERIFY( previous + roll->margin + roll->total <= 1 );
}


// the credits drawn alone, as the effect does
static QSharedPointer<const CreditsRoll> credits( const QString &text )
{
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETCREDITS );
	spec.credits = text;
	return TitleRenderer::credits( spec, W, H, 1.0 );
}

// a usual row, for the 360 lines of the tests
static const double ROW = 64 * H / 1080.0;

// the first and the last column where something is drawn in the rows from "first" on, "count" of them
static void extent( const CreditsRoll &roll, int first, int count, int &left, int &right )
{
	const QImage image = roll.all();
	left = image.width();
	right = -1;
	for ( int y = qRound( roll.margin + first * ROW ); y < qRound( roll.margin + (first + count) * ROW ); ++y ) {
		for ( int x = 0; x < image.width(); ++x ) {
			if ( qAlpha( image.pixel( x, y ) ) > 40 ) {
				left = qMin( left, x );
				right = qMax( right, x );
			}
		}
	}
}



void TestTitles::creditsOptionsChangeTheRows()
{
	double usual = credits( "Hello" )->total;
	QVERIFY( qAbs( usual - ROW ) < 1e-6 );
	// the size of a line, and the room above it
	QVERIFY( qAbs( credits( "{size=200%} Hello" )->total - 2 * usual ) < 1e-6 );
	QVERIFY( qAbs( credits( "{size=50} Hello" )->total - usual / 2 ) < 1e-6 );
	QVERIFY( qAbs( credits( "{space=100%} Hello" )->total - 2 * usual ) < 1e-6 );
	// a heading and a role and its name follow it as well
	QVERIFY( qAbs( credits( "{size=200%} # Cast" )->total - 2 * 96 * H / 1080.0 ) < 1e-6 );
	QVERIFY( qAbs( credits( "{size=200%} Role : Name" )->total - 2 * usual ) < 1e-6 );
	// what is not understood changes nothing, and a brace can be the text
	QVERIFY( qAbs( credits( "{nothing=1, size=abc, align=up} Hello" )->total - usual ) < 1e-6 );
	QVERIFY( qAbs( credits( "\\{size=200%} Hello" )->total - usual ) < 1e-6 );
	QVERIFY( qAbs( credits( "{size=200% Hello" )->total - usual ) < 1e-6 );
}



void TestTitles::creditsOptionsHoldUntilReset()
{
	double usual = ROW;
	// alone on a line they hold for the following ones, and make no row
	QVERIFY( qAbs( credits( "{size=200%}\nA\nB\n{reset}\nC" )->total - 5 * usual ) < 1e-6 );
	// a line with its own options does not change the following ones
	QVERIFY( qAbs( credits( "{size=200%} A\nB" )->total - 3 * usual ) < 1e-6 );
	// the options of a line are added to the ones held
	QVERIFY( qAbs( credits( "{size=200%}\n{space=100%} A\nB" )->total - 5 * usual ) < 1e-6 );
}



void TestTitles::creditsOptionsAlign()
{
	// the longest line gives the width, the others are placed in it
	QSharedPointer<const CreditsRoll> roll = credits( "A very long line to make the roll wide\n{align=left} Short\n{align=right} Short\nShort" );
	QVERIFY( !roll.isNull() );
	int longLeft, longRight, left, right, ignored;
	extent( *roll, 0, 1, longLeft, longRight );
	extent( *roll, 1, 1, left, ignored );
	QVERIFY2( qAbs( left - longLeft ) <= 4, qPrintable( QString( "%1 %2" ).arg( left ).arg( longLeft ) ) );
	extent( *roll, 2, 1, ignored, right );
	QVERIFY2( qAbs( right - longRight ) <= 4, qPrintable( QString( "%1 %2" ).arg( right ).arg( longRight ) ) );
	extent( *roll, 3, 1, left, right );
	QVERIFY( left > longLeft + 30 && right < longRight - 30 );
	QVERIFY( qAbs( (left + right) - (longLeft + longRight) ) <= 6 );
}



void TestTitles::creditsOptionsColor()
{
	QSharedPointer<const CreditsRoll> roll = credits( "{color=#ff0000} WWWWWW\n{color=accent} WWWWWW" );
	QVERIFY( !roll.isNull() );
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETCREDITS );
	const QColor wanted[2] = { QColor( 255, 0, 0 ), spec.accentColor };
	const QImage image = roll->all();
	for ( int row = 0; row < 2; ++row ) {
		int solid = 0, wrong = 0;
		for ( int y = qRound( roll->margin + row * ROW ); y < qRound( roll->margin + (row + 1) * ROW ); ++y ) {
			for ( int x = 0; x < image.width(); ++x ) {
				QRgb pixel = image.pixel( x, y );
				if ( qAlpha( pixel ) < 250 )
					continue;
				QRgb c = qUnpremultiply( pixel );
				++solid;
				if ( qAbs( qRed( c ) - wanted[row].red() ) > 40 || qAbs( qGreen( c ) - wanted[row].green() ) > 40 || qAbs( qBlue( c ) - wanted[row].blue() ) > 40 )
					++wrong;
			}
		}
		QVERIFY2( solid > 20, qPrintable( QString::number( row ) ) );
		// the edges, where the letters meet their shadow, are not the color
		QVERIFY2( wrong < solid / 4, qPrintable( QString( "%1: %2 of %3" ).arg( row ).arg( wrong ).arg( solid ) ) );
	}
}


void TestTitles::creditsJustifiedParagraph()
{
	const double LINE = 56 * H / 1080.0;
	auto band = [LINE]( const CreditsRoll &roll, int line, int &left, int &right ) {
		const QImage image = roll.all();
		left = image.width();
		right = -1;
		for ( int y = qRound( roll.margin + line * LINE ); y < qRound( roll.margin + (line + 1) * LINE ); ++y ) {
			for ( int x = 0; x < image.width(); ++x ) {
				if ( qAlpha( image.pixel( x, y ) ) > 40 ) {
					left = qMin( left, x );
					right = qMax( right, x );
				}
			}
		}
	};

	// broken into lines of the width asked, all of it but the last
	const QString text = "Lorem ipsum dolor sit amet consectetur adipiscing elit sed do eiusmod tempor incididunt ut labore et dolore magna aliqua";
	QSharedPointer<const CreditsRoll> roll = credits( "{align=justify, width=50%} " + text );
	QVERIFY( !roll.isNull() );
	const int lines = qRound( roll->total / LINE );
	QVERIFY2( lines >= 3 && qAbs( roll->total - lines * LINE ) < 1e-6, qPrintable( QString::number( roll->total / LINE ) ) );
	int first, firstRight, left, right;
	band( *roll, 0, first, firstRight );
	QVERIFY2( qAbs( (firstRight - first) - W / 2 ) <= 6, qPrintable( QString( "%1 %2" ).arg( first ).arg( firstRight ) ) );
	for ( int line = 1; line < lines - 1; ++line ) {
		band( *roll, line, left, right );
		QVERIFY2( qAbs( left - first ) <= 4 && qAbs( right - firstRight ) <= 4, qPrintable( QString( "%1: %2 %3" ).arg( line ).arg( left ).arg( right ) ) );
	}
	// the last one is not stretched
	band( *roll, lines - 1, left, right );
	QVERIFY( qAbs( left - first ) <= 4 && right <= firstRight + 4 );

	// the lines of the text, to read it more easily there, are one paragraph
	const QStringList words = text.split( ' ' );
	QString broken = "{align=justify, width=50%}\n" + words.mid( 0, 5 ).join( ' ' ) + "\n" + words.mid( 5, 7 ).join( ' ' ) + "\n   " + words.mid( 12 ).join( ' ' );
	QSharedPointer<const CreditsRoll> joined = credits( broken );
	QCOMPARE( joined->total, roll->total );
	QCOMPARE( joined->all(), roll->all() );
	// up to an empty line, or other options
	QSharedPointer<const CreditsRoll> two = credits( "{align=justify, width=50%}\nA B C\n\nD E F" );
	QVERIFY( qAbs( two->total - (2 * LINE + 44 * H / 1080.0) ) < 1e-6 );
	two = credits( "{align=justify, width=50%}\nA B C\n{color=#ff0000} D E F" );
	QVERIFY( qAbs( two->total - 2 * LINE ) < 1e-6 );

	// what fits in a line stays as it is
	roll = credits( "{align=justify, width=50%} Short text" );
	QVERIFY( qAbs( roll->total - LINE ) < 1e-6 );
	band( *roll, 0, left, right );
	QVERIFY( right - left < W / 4 );

	// a colon or a word apart is no role, and a paragraph goes on after the options held
	roll = credits( "{align=justify, width=50%}\nA : B\n{align=center} C" );
	QVERIFY( qAbs( roll->total - (LINE + ROW) ) < 1e-6 );
}



void TestTitles::noCaptionDrawsNothing()
{
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETSUBTITLES );
	spec.caption = "";
	QCOMPARE( drawnPixels( draw( spec, 1, 5 ) ), 0 );
}



void TestTitles::creditsSliceIsTheSameAsTheWhole()
{
	QStringList lines;
	for ( int i = 0; i < 40; ++i )
		lines << QString( "Role %1 : Somebody Number %1" ).arg( i ) << "# Heading " + QString::number( i );
	QSharedPointer<const CreditsRoll> roll = credits( lines.join( '\n' ) );
	QVERIFY( !roll.isNull() );
	const QImage whole = roll->all();
	QCOMPARE( whole.height(), roll->height );
	// slices of any height, which cut rows, are what the whole shows there
	const QList<int> firsts = QList<int>() << 0 << 1 << 100 << 337 << 640 << roll->height - 200;
	foreach ( int first, firsts ) {
		const int count = 2 * H + 4;
		QImage slice = roll->draw( first, count );
		QCOMPARE( slice.size(), QSize( roll->width, count ) );
		QCOMPARE( slice, whole.copy( 0, first, roll->width, count ) );
	}
	// above and under the roll there is nothing
	QCOMPARE( drawnPixels( roll->draw( -300, 200 ) ), 0 );
	QCOMPARE( drawnPixels( roll->draw( roll->height + 10, 200 ) ), 0 );
}



void TestTitles::creditsAreNotLimitedInLength()
{
	QStringList lines;
	for ( int i = 0; i < 4000; ++i )
		lines << QString( "Line %1" ).arg( i );
	QSharedPointer<const CreditsRoll> roll = credits( lines.join( '\n' ) );
	QVERIFY( !roll.isNull() );
	// 4000 rows are more than the 40000 pixels which used to be the limit
	QVERIFY( roll->height > 40000 );
	// the end is there
	QImage end = roll->draw( roll->height - H, H );
	QVERIFY( drawnPixels( end ) > 0 );
}



// a long subtitle is shown while many short ones come and go
void TestTitles::longSubtitleStaysWhileOthersCome()
{
	QString srt = "1\n00:00:00,000 --> 00:01:40,000\nThe long one\n\n";
	for ( int i = 0; i < 8; ++i )
		srt += QString( "%1\n00:00:%2,000 --> 00:00:%3,000\nShort %1\n\n" ).arg( i + 2 ).arg( 10 + 2 * i ).arg( 11 + 2 * i );
	Subtitles subtitles;
	QVERIFY( Subtitles::parse( srt, subtitles.entries ) );
	QCOMPARE( subtitles.entries.count(), 9 );
	// in the middle of the short ones, which are shown when they are there
	QCOMPARE( subtitles.entries[subtitles.indexAt( 10.5 )].text, QString( "Short 2" ) );
	// between two of them, and after all of them, the long one is the one shown
	int between = subtitles.indexAt( 11.5 );
	QVERIFY( between >= 0 );
	QCOMPARE( subtitles.entries[between].text, QString( "The long one" ) );
	int after = subtitles.indexAt( 50.0 );
	QVERIFY( after >= 0 );
	QCOMPARE( subtitles.entries[after].text, QString( "The long one" ) );
	QCOMPARE( subtitles.indexAt( 101.0 ), -1 );
}
