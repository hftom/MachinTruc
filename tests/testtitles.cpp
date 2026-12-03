#include <QImage>
#include <QPainter>

#include "vfx/titlerenderer.h"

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
	for ( int reveal = TitleSpec::TYPEWRITER; reveal <= TitleSpec::LINES; ++reveal ) {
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



void TestTitles::noCaptionDrawsNothing()
{
	TitleSpec spec = TitleSpec::preset( TitleSpec::PRESETSUBTITLES );
	spec.caption = "";
	QCOMPARE( drawnPixels( draw( spec, 1, 5 ) ), 0 );
}
