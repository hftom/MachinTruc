#include <epoxy/gl.h>

#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QGuiApplication>

#include <functional>
#include "engine/frame.h"
#include "engine/flowinterpolator.h"

#include "testflow.h"
#include "testwindow.h"



namespace {

const int W = 160, H = 96;

// a picture of 8 bits: gray 60, with a square of gray 200 which has its left side at x, and a gradient on both so that
// the flow has something to hold on to
void picture( Frame *f, int x, quint32 mmi, int square = 40 )
{
	f->setVideoFrame( Frame::YUV420P, W, H, 1.0, false, false, 0, 40000 );
	f->bitDepth = 8;
	f->mmi = mmi;
	f->mmiProvider = "test";
	uint8_t *y = f->data();
	for ( int j = 0; j < H; ++j )
		for ( int i = 0; i < W; ++i ) {
			bool in = i >= x && i < x + square && j >= 28 && j < 28 + square;
			y[j * W + i] = in ? 190 + ( ( i - x ) * 20 / square ) + ( ( ( i + j ) & 3 ) * 2 ) : 60 + ( i * 30 / W ) + ( ( ( i * 7 + j * 3 ) % 5 ) * 2 );
		}
	// no color
	memset( f->data() + W * H, 128, W * H / 2 );
}



// the gray of the pixel (x, y) of the picture the interpolator made, as a number from 0 to 255
class Reader
{
public:
	Reader( unsigned int texture ) {
		GLuint fb;
		glGenFramebuffers( 1, &fb );
		glBindFramebuffer( GL_FRAMEBUFFER, fb );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0 );
		data.resize( W * H * 4 );
		glReadPixels( 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, data.data() );
		glBindFramebuffer( GL_FRAMEBUFFER, 0 );
		glDeleteFramebuffers( 1, &fb );
	}
	int at( int x, int y ) const { return (uchar)data[( y * W + x ) * 4]; }
	QByteArray data;
};



// a GL context for the test, on its own
struct Context
{
	Context() {
		surface.create();
		context.create();
		ok = context.makeCurrent( &surface );
	}
	~Context() { context.doneCurrent(); }
	QOffscreenSurface surface;
	QOpenGLContext context;
	bool ok;
};


// a texture of all the sizes, like a photograph, the same wherever it is looked at: the picture of an offset of it is a
// picture moved by that offset. `object` puts a lighter disc on it, which has a texture of its own.
int noise( int x, int y )
{
	quint32 n = (quint32)x * 374761393u + (quint32)y * 668265263u;
	n = ( n ^ ( n >> 13 ) ) * 1274126177u;
	return ( n ^ ( n >> 16 ) ) & 255;
}

double smooth( double x, double y, int cell )
{
	int cx = qFloor( x / cell ), cy = qFloor( y / cell );
	double fx = x / cell - cx, fy = y / cell - cy;
	fx = fx * fx * ( 3 - 2 * fx );
	fy = fy * fy * ( 3 - 2 * fy );
	double a = noise( cx, cy ), b = noise( cx + 1, cy ), c = noise( cx, cy + 1 ), d = noise( cx + 1, cy + 1 );
	return ( a + ( b - a ) * fx ) * ( 1 - fy ) + ( c + ( d - c ) * fx ) * fy;
}

int textureAt( int x, int y, int seed )
{
	double v = 0, amp = 1, total = 0;
	for ( int cell = 64; cell >= 2; cell /= 2 ) {
		v += amp * smooth( x + seed * 1000, y + seed * 777, cell );
		total += amp;
		amp *= 0.8;
	}
	return qBound( 0, (int)( 128 + ( v / total - 127.5 ) * 2.2 ), 255 );
}

void texturePicture( Frame *f, int ox, int oy, quint32 mmi, int discX = -1000, int discR = 0 )
{
	f->setVideoFrame( Frame::YUV420P, W, H, 1.0, false, false, 0, 40000 );
	f->bitDepth = 8;
	f->mmi = mmi;
	f->mmiProvider = "test";
	uint8_t *y = f->data();
	for ( int j = 0; j < H; ++j )
		for ( int i = 0; i < W; ++i ) {
			bool in = ( i - discX ) * ( i - discX ) + ( j - H / 2 ) * ( j - H / 2 ) < discR * discR;
			y[j * W + i] = in ? qBound( 0, textureAt( i - discX + 500, j - H / 2 + 500, 5 ) * 6 / 10 + 120, 255 ) : textureAt( i + ox, j + oy, 1 );
		}
	memset( f->data() + W * H, 128, W * H / 2 );
}

// the mean difference of two grays, in the rectangle
double meanDifference( const Reader &r, int x0, int y0, int x1, int y1, std::function<int(int,int)> truth )
{
	double sum = 0;
	for ( int y = y0; y < y1; ++y )
		for ( int x = x0; x < x1; ++x )
			sum += qAbs( r.at( x, y ) - truth( x, y ) );
	return sum / ( ( x1 - x0 ) * ( y1 - y0 ) );
}

}



void TestFlow::aPairKeepsBothPictures()
{
	Frame a, b, pair;
	picture( &a, 10, 1 );
	picture( &b, 30, 2 );
	QVERIFY( Frame::pairVideo( &pair, &a, &b, 0.25 ) );
	QVERIFY( pair.isFlow() );
	QCOMPARE( pair.flowA, 1u );
	QCOMPARE( pair.flowB, 2u );
	QCOMPARE( pair.flowWeight, 0.25 );
	int size = Frame::videoSize( Frame::YUV420P, W, H, 8 );
	QVERIFY( !memcmp( pair.data(), a.data(), size ) );
	QVERIFY( !memcmp( pair.data() + size, b.data(), size ) );

	// the pictures need a number, and to be of the same kind
	Frame c, pair2;
	picture( &c, 10, 0 );
	QVERIFY( !Frame::pairVideo( &pair2, &c, &b, 0.5 ) );
	QVERIFY( !pair2.isFlow() );
}



// the square goes 16 pixels in the picture; in the middle it has gone 8: a mix would show two squares, each half as bright
void TestFlow::whatMovesGoesThroughTheMiddle()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Context ctx;
	QVERIFY( ctx.ok );
	Frame a, b, pair;
	picture( &a, 40, 1 );
	picture( &b, 56, 2 );
	QVERIFY( Frame::pairVideo( &pair, &a, &b, 0.5 ) );

	FlowInterpolator interpolator;
	unsigned int tex = interpolator.render( &pair );
	QVERIFY( tex );
	Reader r( tex );
	int y = 28 + 20;
	// the square is at 48 to 88 now; 42 is in the square of the first picture only, 92 in the second one only, 66 in the middle
	int bright = r.at( 66, y ), background = r.at( 20, y );
	QVERIFY2( bright > 180, qPrintable( QString::number( bright ) ) );
	QVERIFY2( background < 100, qPrintable( QString::number( background ) ) );
	int onlyInFirst = r.at( 42, y ), onlyInSecond = r.at( 92, y );
	QVERIFY2( onlyInFirst < 110, qPrintable( QString( "the left side: %1" ).arg( onlyInFirst ) ) );
	QVERIFY2( onlyInSecond < 110, qPrintable( QString( "the right side: %1" ).arg( onlyInSecond ) ) );
	// and inside the square of the middle, at the sides of the pictures
	QVERIFY2( r.at( 52, y ) > 150, qPrintable( QString::number( r.at( 52, y ) ) ) );
	QVERIFY2( r.at( 82, y ) > 150, qPrintable( QString::number( r.at( 82, y ) ) ) );
}



void TestFlow::aPictureWithoutMotionIsAMix()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Context ctx;
	QVERIFY( ctx.ok );
	// the same picture, a little lighter: no motion, so a mix
	Frame a, b, pair;
	picture( &a, 40, 1 );
	picture( &b, 40, 2 );
	for ( int i = 0; i < W * H; ++i )
		b.data()[i] = qMin( 255, b.data()[i] + 40 );
	QVERIFY( Frame::pairVideo( &pair, &a, &b, 0.5 ) );
	FlowInterpolator interpolator;
	unsigned int tex = interpolator.render( &pair );
	QVERIFY( tex );
	// the background, whose gray is 60 to 90 in A and 40 more in B, goes through the converter of the colors to a gray in between:
	// as the plain picture A and B themselves come out in the tests below
	int x = 20, y = 10;
	pair.flowWeight = 0;
	unsigned int texA = interpolator.render( &pair );
	QVERIFY( texA );
	int onlyA = Reader( texA ).at( x, y );
	pair.flowWeight = 1.0;
	unsigned int texB = interpolator.render( &pair );
	int onlyB = Reader( texB ).at( x, y );
	QVERIFY( onlyB > onlyA + 20 );
	pair.flowWeight = 0.5;
	int mid = Reader( interpolator.render( &pair ) ).at( x, y );
	QVERIFY2( qAbs( mid - ( onlyA + onlyB ) / 2 ) <= 4, qPrintable( QString( "%1 %2 %3" ).arg( onlyA ).arg( mid ).arg( onlyB ) ) );
}



void TestFlow::theWeightPicksTheEnds()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Context ctx;
	QVERIFY( ctx.ok );
	Frame a, b, pair;
	picture( &a, 40, 1 );
	picture( &b, 56, 2 );
	QVERIFY( Frame::pairVideo( &pair, &a, &b, 0.0 ) );
	FlowInterpolator interpolator;
	// at the beginning, the first picture as it is: the square is at 40
	Reader r( interpolator.render( &pair ) );
	int y = 28 + 20;
	QVERIFY( r.at( 44, y ) > 170 );
	QVERIFY( r.at( 36, y ) < 110 );
	// and the next one, which has the second picture of this one as its first: only a picture is sent again
	Frame c, next;
	picture( &c, 72, 3 );
	QVERIFY( Frame::pairVideo( &next, &b, &c, 0.0 ) );
	Reader r2( interpolator.render( &next ) );
	QVERIFY( r2.at( 60, y ) > 170 );
	QVERIFY( r2.at( 52, y ) < 110 );
}



void TestFlow::bigMotionsAreFound_data()
{
	QTest::addColumn<int>( "motion" );
	// in points, of the 160 of the picture: the half of the width and more, which the pyramid of the flow must reach
	QTest::newRow( "a tenth" ) << 16;
	QTest::newRow( "a sixth" ) << 28;
	QTest::newRow( "a quarter" ) << 40;
}

// the picture moves as a whole; the middle picture is the one moved by half of it, which is known: a mix of the two would be
// off by what the texture changes over half of the motion
void TestFlow::bigMotionsAreFound()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	QFETCH( int, motion );
	Context ctx;
	QVERIFY( ctx.ok );
	const int dy = motion / 4;
	Frame a, b, pair;
	texturePicture( &a, 0, 0, 1 );
	texturePicture( &b, motion, dy, 2 );
	QVERIFY( Frame::pairVideo( &pair, &a, &b, 0.5 ) );
	FlowInterpolator interpolator;
	unsigned int tex = interpolator.render( &pair );
	QVERIFY( tex );
	Reader r( tex );
	auto truth = [&]( int x, int y ) { return textureAt( x + motion / 2, y + dy / 2, 1 ); };
	auto mix = [&]( int x, int y ) { return ( textureAt( x, y, 1 ) + textureAt( x + motion, y + dy, 1 ) ) / 2; };
	// where both pictures have the same part of the texture
	int m = motion + 4;
	double flow = meanDifference( r, m, m, W - m, H - m, truth );
	double reference = 0;
	for ( int y = m; y < H - m; ++y )
		for ( int x = m; x < W - m; ++x )
			reference += qAbs( mix( x, y ) - truth( x, y ) );
	reference /= ( W - 2 * m ) * ( H - 2 * m );
	QVERIFY2( reference > 8, qPrintable( QString( "the motion changes nothing, the test shows nothing: %1" ).arg( reference ) ) );
	QVERIFY2( flow < reference / 4, qPrintable( QString( "off by %1 gray levels, a mix is off by %2" ).arg( flow ).arg( reference ) ) );
}

// a lighter disc goes a long way over a still background: the middle picture has it half way, and the background around it is
// not dragged along with it
void TestFlow::whatMovesDoesNotDragTheBackground()
{
	if ( !TestWindow::available() )
		QSKIP( "no OpenGL" );
	Context ctx;
	QVERIFY( ctx.ok );
	const int radius = 26, motion = 24, x0 = 50;
	Frame a, b, pair;
	texturePicture( &a, 0, 0, 1, x0, radius );
	texturePicture( &b, 0, 0, 2, x0 + motion, radius );
	QVERIFY( Frame::pairVideo( &pair, &a, &b, 0.5 ) );
	FlowInterpolator interpolator;
	unsigned int tex = interpolator.render( &pair );
	QVERIFY( tex );
	Reader r( tex );
	Frame t;
	texturePicture( &t, 0, 0, 3, x0 + motion / 2, radius );
	// the middle one: the points of the disc of the middle, and the still background above it
	double inside = 0, around = 0;
	int ni = 0, na = 0;
	for ( int y = 0; y < H; ++y )
		for ( int x = 0; x < W; ++x ) {
			int diff = qAbs( r.at( x, y ) - t.data()[y * W + x] );
			int dx = x - ( x0 + motion / 2 ), dyy = y - H / 2;
			if ( dx * dx + dyy * dyy < ( radius - 4 ) * ( radius - 4 ) ) {
				inside += diff;
				++ni;
			}
			// the background which no disc has been on: above and below
			else if ( y < H / 2 - radius - 6 || y > H / 2 + radius + 6 ) {
				around += diff;
				++na;
			}
		}
	inside /= ni;
	around /= na;
	QVERIFY2( inside < 7, qPrintable( QString( "the disc is not where it should be: off by %1" ).arg( inside ) ) );
	QVERIFY2( around < 1.0, qPrintable( QString( "the background is dragged: off by %1" ).arg( around ) ) );
}
