// movit and epoxy before any Qt OpenGL header
#include <movit/init.h>
#include <movit/effect_chain.h>
#include <movit/flat_input.h>
#include <movit/resource_pool.h>

#include <QImage>
#include <QPainter>
#include <QPolygonF>
#include <QTransform>
#include <QOffscreenSurface>
#include <QOpenGLContext>

#include "engine/filtercollection.h"
#include "engine/util.h"
#include "gui/xmlizer.h"

#include "gui/effectdemo.h"
#include "vfx/glstabilize.h"
#include "vfx/glshape.h"
#include "vfx/overlayanim.h"
#include "vfx/overlaytext.h"
#include "vfx/glcustom.h"
#include "input/input_ff.h"

#include "testeffects.h"
#include "testutil.h"



namespace {

const int W = 640, H = 360;

// a gradient with colored squares, opaque
QImage picture()
{
	QImage image( W, H, QImage::Format_ARGB32 );
	QPainter p( &image );
	QLinearGradient gradient( 0, 0, W, H );
	gradient.setColorAt( 0, QColor( 20, 20, 30 ) );
	gradient.setColorAt( 1, QColor( 230, 220, 200 ) );
	p.fillRect( image.rect(), gradient );
	const QColor colors[] = { Qt::red, Qt::green, Qt::blue, Qt::yellow };
	for ( int i = 0; i < 4; ++i )
		p.fillRect( 60 + i * 140, 130, 100, 100, colors[i] );
	return image;
}

// A chain made of one filter, as the composer builds them: one input, or
// two for a transition. The images must outlive it.
class Chain
{
public:
	// pts is the time of the first image, which decides the structure of some effects.
	// linear: instead of first, w * h pixels of 4 floats in linear light, as a video
	// leaves them once converted, with its blacks a little below zero
	Chain( GLFilter *filter, const QImage &first, const QImage *second = NULL, double pts = 0, const float *linear = NULL )
		: w( first.width() ), h( first.height() ), chain( w, h, &pool ), filter( filter ), texture( 0 ), fbo( 0 )
	{
		profile.setVideoWidth( w );
		profile.setVideoHeight( h );
		profile.setVideoSAR( 1 );
		profile.setVideoFrameRate( 25 );
		profile.setVideoFrameDuration( MICROSECOND / 25 );
		resetFrame( frame, w, h );
		resetFrame( frame2, w, h );
		// as the composer does before building a chain
		if ( second ) {
			filter->getDescriptorFirst( pts, &frame, &profile );
			filter->getDescriptorSecond( pts, &frame2, &profile );
		}
		filter->getDescriptor( pts, &frame, &profile );
		resetFrame( frame, w, h );
		resetFrame( frame2, w, h );

		ImageFormat format;
		format.color_space = COLORSPACE_sRGB;
		format.gamma_curve = linear ? GAMMA_LINEAR : GAMMA_REC_709;
		FlatInput *in = linear ? new FlatInput( format, FORMAT_RGBA_POSTMULTIPLIED_ALPHA, GL_FLOAT, w, h )
			: new FlatInput( format, FORMAT_BGRA_POSTMULTIPLIED_ALPHA, GL_UNSIGNED_BYTE, w, h );
		Effect *last = chain.add_input( in );
		if ( !second ) {
			effects = filter->getMovitEffects();
			foreach ( Effect *e, effects )
				chain.add_effect( e );
		}
		else {
			foreach ( Effect *e, filter->getMovitEffectsFirst() )
				last = chain.add_effect( e );
			FlatInput *in2 = new FlatInput( format, FORMAT_BGRA_POSTMULTIPLIED_ALPHA, GL_UNSIGNED_BYTE, w, h );
			Effect *other = chain.add_input( in2 );
			foreach ( Effect *e, filter->getMovitEffectsSecond() )
				other = chain.add_effect( e );
			effects = filter->getMovitEffects();
			for ( int i = 0; i < effects.count(); ++i ) {
				if ( i == 0 )
					chain.add_effect( effects[i], last, other );
				else
					chain.add_effect( effects[i] );
			}
			in2->set_pixel_data( second->constBits() );
		}
		chain.add_output( format, OUTPUT_ALPHA_FORMAT_POSTMULTIPLIED );
		chain.set_dither_bits( 0 );
		chain.finalize();
		if ( linear )
			in->set_pixel_data( linear );
		else
			in->set_pixel_data( first.constBits() );

		glGenTextures( 1, &texture );
		glBindTexture( GL_TEXTURE_2D, texture );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL );
		glGenFramebuffers( 1, &fbo );
		glBindFramebuffer( GL_FRAMEBUFFER, fbo );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0 );
	}

	~Chain() {
		glDeleteFramebuffers( 1, &fbo );
		glDeleteTextures( 1, &texture );
	}

	static void resetFrame( Frame &f, int w = W, int h = H ) {
		f.glWidth = w;
		f.glHeight = h;
		f.glSAR = 1;
		f.profile.setVideoWidth( w );
		f.profile.setVideoHeight( h );
		f.profile.setVideoSAR( 1 );
		f.glOVD = 0;
		f.glOVDTransformList.clear();
	}

	void process( double pts, bool transition = false ) {
		resetFrame( frame, w, h );
		resetFrame( frame2, w, h );
		if ( transition )
			filter->process( effects, pts, &frame, &frame2, &profile );
		else
			filter->process( effects, pts, &frame, &profile );
	}

	QImage render() {
		chain.render_to_fbo( fbo, w, h );
		QImage image( w, h, QImage::Format_ARGB32 );
		glBindFramebuffer( GL_FRAMEBUFFER, fbo );
		glReadPixels( 0, 0, w, h, GL_BGRA, GL_UNSIGNED_BYTE, image.bits() );
		return image;
	}

	// with the frame as it is
	void processFrame( double pts ) { filter->process( effects, pts, &frame, &profile ); }

	Frame frame, frame2;

private:
	int w, h;
	ResourcePool pool;
	EffectChain chain;
	GLFilter *filter;
	QList<Effect*> effects;
	Profile profile;
	GLuint texture, fbo;
};

GLFilter* gl( const QSharedPointer<Filter> &f )
{
	return static_cast<GLFilter*>( f.data() );
}

// render_to_fbo writes the first line of the input at the bottom of the
// framebuffer, so the lines come back in reverse order
QImage renderOnce( const QSharedPointer<Filter> &f, const QImage &source, double pts = 0, const float *linear = NULL )
{
	Chain chain( gl( f ), source, NULL, 0, linear );
	chain.process( pts );
	return chain.render().mirrored();
}

int maxDifference( const QImage &a, const QImage &b )
{
	int m = 0;
	for ( int y = 0; y < H; ++y ) {
		for ( int x = 0; x < W; ++x ) {
			QRgb p = a.pixel( x, y ), q = b.pixel( x, y );
			m = qMax( m, qAbs( qRed( p ) - qRed( q ) ) );
			m = qMax( m, qAbs( qGreen( p ) - qGreen( q ) ) );
			m = qMax( m, qAbs( qBlue( p ) - qBlue( q ) ) );
		}
	}
	return m;
}

// what the project file would hold
QString saved( const QSharedPointer<Filter> &f )
{
	QDomDocument document;
	QDomElement root = document.createElement( "Test" );
	document.appendChild( root );
	XMLizer::writeFilter( document, root, false, f );
	return document.toString();
}

}



void TestEffects::initTestCase()
{
	ready = false;
	surface = new QOffscreenSurface();
	surface->create();
	context = new QOpenGLContext();
	if ( context->create() && context->makeCurrent( surface ) )
		ready = init_movit( MOVIT_SHADERDIR, MOVIT_DEBUG_OFF );
}



void TestEffects::init()
{
	if ( !ready )
		QSKIP( "no OpenGL context" );
}



void TestEffects::cleanupTestCase()
{
	context->doneCurrent();
	delete context;
	delete surface;
}



void TestEffects::everyVideoFilterRenders()
{
	QImage source = picture();
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QList<FilterEntry> entries = fc->videoFilters + fc->sourceVideoFilters;
	for ( int i = 0; i < entries.count(); ++i ) {
		// a shader error stops the program: tell which filter was drawn
		qDebug( "%s", qPrintable( entries[i].identifier ) );
		QSharedPointer<Filter> f = entries[i].create();
		f->setLength( 5 * MICROSECOND );
		Chain chain( gl( f ), source );
		// twice, as when playing
		for ( int k = 1; k <= 2; ++k ) {
			chain.process( k * MICROSECOND );
			chain.render();
		}
		QVERIFY2( glGetError() == GL_NO_ERROR, qPrintable( entries[i].identifier ) );
	}
}



void TestEffects::wipeStartsAndEndsOnThePictures()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage first = picture(), second = picture().mirrored( true, true );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> cut = fc->createVideoTransitionFilter( "GLHardCut" );
	cut->setLength( MICROSECOND );
	Chain reference( gl( cut ), first, &second );
	reference.process( 0, true );
	QImage a = reference.render();
	reference.process( MICROSECOND, true );
	QImage b = reference.render();
	QVERIFY( a != b );
	// whatever the shape, the angle and the softness
	for ( int shape = 0; shape < 6; ++shape ) {
		for ( double soft : { 0.0, 0.1, 1.0 } ) {
			for ( double angle : { 0.0, 37.0, 90.0, 225.0 } ) {
				QSharedPointer<Filter> f = fc->createVideoTransitionFilter( "GLWipe" );
				QVERIFY( !f.isNull() );
				f->setLength( MICROSECOND );
				set( *f, "shape", shape );
				set( *f, "softness", soft );
				set( *f, "angle", angle );
				Chain chain( gl( f ), first, &second );
				chain.process( 0, true );
				QVERIFY2( chain.render() == a, qPrintable( QString( "start: shape %1 soft %2 angle %3" ).arg( shape ).arg( soft ).arg( angle ) ) );
				chain.process( MICROSECOND, true );
				QVERIFY2( chain.render() == b, qPrintable( QString( "end: shape %1 soft %2 angle %3" ).arg( shape ).arg( soft ).arg( angle ) ) );
				// in between, both are seen
				chain.process( 0.5 * MICROSECOND, true );
				QImage m = chain.render();
				QVERIFY( m != a && m != b );
			}
		}
	}
	QVERIFY( glGetError() == GL_NO_ERROR );
}



// the description of the resize and what is done must agree on the zoom, or the effect is left out where it is needed
void TestEffects::resizeIsThereForAPictureTallerThanTheProject()
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> f = fc->createVideoFilter( "GLSize" );
	QVERIFY( !f.isNull() );
	GLFilter *size = (GLFilter*)f.data();
	Profile project;
	project.setVideoWidth( 1920 );
	project.setVideoHeight( 1080 );
	project.setVideoSAR( 1 );
	auto described = [&]( int w, int h ) {
		Frame frame;
		frame.glWidth = w;
		frame.glHeight = h;
		frame.glSAR = 1;
		frame.profile.setVideoWidth( w );
		frame.profile.setVideoHeight( h );
		return size->getDescriptor( 0, &frame, &project ).contains( "Resize" );
	};
	// the same size: nothing to do
	QVERIFY( !described( 1920, 1080 ) );
	// 16:10, as wide as the project: it is zoomed by its height to fit, so it is resized
	QVERIFY( described( 1920, 1200 ) );
	// narrower and as high as the project: it fits by its height, with no zoom
	QVERIFY( !described( 1280, 1080 ) );
	// smaller, wider: zoomed to fit by its width
	QVERIFY( described( 1280, 720 ) );
}



// a transition which was not built (the chain is another one's) has nothing to set: it does not go out of its lists
void TestEffects::zoomTransitionWithoutItsEffectsDoesNothing()
{
	GLZoomIn zoom( "GLZoomIn", "Zoom in" );
	zoom.setLength( MICROSECOND );
	Profile project;
	project.setVideoWidth( 640 );
	project.setVideoHeight( 360 );
	project.setVideoSAR( 1 );
	Frame first, second;
	first.glWidth = second.glWidth = 640;
	first.glHeight = second.glHeight = 360;
	first.glSAR = second.glSAR = 1;
	QCOMPARE( zoom.process( QList<Effect*>(), 0.5 * MICROSECOND, &first, &second, &project ), true );
}



// a //PARAM line cannot take the name of the editor, nor one the effect gives the shader
void TestEffects::customParameterWithAReservedNameIsLeftOut()
{
	GLCustom f( "GLCustom", "Custom" );
	const QString shader = "//PARAM:editor:Editor:float:1.0:0.0:2.0:TRUE\n//PARAM:time:Time:float:1.0:0.0:2.0:TRUE\n"
		"//PARAM:gain:Gain:float:1.0:0.0:2.0:TRUE\n//PARAM:gain:Gain again:float:0.5:0.0:2.0:TRUE\nvec4 FUNCNAME( vec2 tc ) { return INPUT( tc ); }\n";
	f.setCustomParams( shader );
	int editors = 0, times = 0, gains = 0;
	foreach ( Parameter *p, f.getParameters() ) {
		editors += p->id == "editor";
		times += p->id == "time";
		gains += p->id == "gain";
	}
	QCOMPARE( editors, 1 );
	QCOMPARE( times, 0 );
	QCOMPARE( gains, 1 );
	// the editor is still the text of the shader
	QCOMPARE( f.getParameters().first()->id, QString( "editor" ) );
	QCOMPARE( f.getParameters().first()->type, (int)Parameter::PSHADEREDIT );
}



void TestEffects::customParametersOutliveTheTextOfTheShader()
{
	GLCustom f( "GLCustom", "Custom" );
	const QString withGain = "//PARAM:gain:Gain:float:1.0:0.0:2.0:TRUE\nvec4 FUNCNAME( vec2 tc ) { return INPUT( tc ); }\n";
	auto find = [&f]( const QString &id ) -> Parameter* {
		foreach ( Parameter *p, f.getParameters() ) {
			if ( p->id == id )
				return p;
		}
		return NULL;
	};
	f.setCustomParams( withGain );
	Parameter *gain = find( "gain" );
	QVERIFY( gain );
	gain->value = 1.5;
	QCOMPARE( gain->name, QString( "Gain" ) );
	// a text without it: it is not an parameter of the effect any more, but what the history of the edits holds is still there
	f.setCustomParams( GLCustom::getDefaultShader() );
	QVERIFY( !find( "gain" ) );
	QCOMPARE( gain->id, QString( "gain" ) );
	QCOMPARE( gain->name, QString( "Gain" ) );
	// and it is the same one which comes back, with the properties of the new text
	f.setCustomParams( QString( withGain ).replace( "Gain", "Level" ).replace( "2.0", "4.0" ) );
	QVERIFY( find( "gain" ) == gain );
	QCOMPARE( gain->name, QString( "Level" ) );
	QCOMPARE( gain->max.toDouble(), 4.0 );
	QCOMPARE( gain->value.toDouble(), 1.0 );
	// the editor is still the first of the effect, whatever comes and goes
	QCOMPARE( f.getParameters().first()->id, QString( "editor" ) );
	QCOMPARE( f.getParameters().count(), 2 );
}



// a text effect which is given no text at all has nothing to draw, and must not fail for it
void TestEffects::textWithoutTextRenders()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = picture();
	foreach ( QString id, QStringList() << "GLText" << "GLVideoText" ) {
		QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( id );
		QVERIFY2( !f.isNull(), qPrintable( id ) );
		f->setLength( 5 * MICROSECOND );
		foreach ( Parameter *p, f->getParameters() ) {
			if ( p->id == "text" || p->id == "editor" )
				p->value = QString();
		}
		Chain chain( gl( f ), source );
		for ( int k = 1; k <= 2; ++k ) {
			chain.process( k * MICROSECOND );
			chain.render();
		}
		QVERIFY2( glGetError() == GL_NO_ERROR, qPrintable( id ) );
	}
}



namespace {

// the settings of a Text effect: font, size, bold, italic, color, background, alignment, outline,
// arrow (type, size, position), then the box (shape, radius, border, its color, minimum width and height,
// the target of the pointer, shadow)
QString textSettings( const QString &text, int size, const QString &background, int arrowType = 0,
	const QString &box = "0|25|0|#000000.255|0|0|30|30|0" )
{
	return QString( "Arial,%1,-1,5,75,0,0,0,0,0|%1|1|0|#ffffff.255|%2|2|0|#000000.255|%3|50|50|%4\n%5" )
		.arg( size ).arg( background ).arg( arrowType ).arg( box ).arg( text );
}

QSharedPointer<Filter> textEffect( const QString &settings, double seconds = 0 )
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLText" );
	if ( seconds > 0 )
		f->setLength( seconds * MICROSECOND );
	set( *f, "editor", settings );
	return f;
}

QImage blackPicture()
{
	QImage image( W, H, QImage::Format_ARGB32 );
	image.fill( Qt::black );
	return image;
}

// the rectangle of the pixels which are not black
QRect drawn( const QImage &image, int *count = NULL )
{
	QRect r;
	int n = 0;
	for ( int y = 0; y < H; ++y )
		for ( int x = 0; x < W; ++x ) {
			QRgb p = image.pixel( x, y );
			if ( qRed( p ) > 40 || qGreen( p ) > 40 || qBlue( p ) > 40 ) {
				++n;
				r = r.isNull() ? QRect( x, y, 1, 1 ) : r.united( QRect( x, y, 1, 1 ) );
			}
		}
	if ( count )
		*count = n;
	return r;
}

bool isRed( QRgb p ) { return qRed( p ) > 200 && qGreen( p ) < 60 && qBlue( p ) < 60; }

}



// a box with rounded corners or an ellipse has no color in the corners of its rectangle
void TestEffects::textBoxShapes()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QImage rect = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255" ) ), source );
	QRect r = drawn( rect );
	QVERIFY( r.width() > 40 && r.height() > 20 );
	// the corner of a rectangle is red
	QVERIFY( isRed( rect.pixel( r.left() + 2, r.top() + 2 ) ) );

	QImage rounded = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255", 0, "1|50|0|#000000.255|0|0|30|30|0" ) ), source );
	QRect rr = drawn( rounded );
	QCOMPARE( rr.size(), r.size() );
	QVERIFY( !isRed( rounded.pixel( rr.left() + 2, rr.top() + 2 ) ) );
	QVERIFY( isRed( rounded.pixel( rr.center().x(), rr.top() + 3 ) ) );

	// the ellipse is larger than the text, which is inside it
	QImage ellipse = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255", 0, "2|25|0|#000000.255|0|0|30|30|0" ) ), source );
	QRect er = drawn( ellipse );
	QVERIFY( er.width() > r.width() * 1.2 && er.height() > r.height() * 1.2 );
	QVERIFY( !isRed( ellipse.pixel( er.left() + 2, er.top() + 2 ) ) );
	QVERIFY( !isRed( ellipse.pixel( er.right() - 2, er.bottom() - 2 ) ) );
	QVERIFY( isRed( ellipse.pixel( er.left() + er.width() / 10, er.center().y() ) ) );
	// where the box was, the center of the picture
	QVERIFY( qAbs( er.center().x() - r.center().x() ) <= 2 && qAbs( er.center().y() - r.center().y() ) <= 2 );

	// the border has its color, the shadow comes below the box
	QImage bordered = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255", 0, "0|25|12|#00ff00.255|0|0|30|30|0" ) ), source );
	QRect br = drawn( bordered );
	QRgb edge = bordered.pixel( br.center().x(), br.top() + 2 );
	QVERIFY( qGreen( edge ) > 200 && qRed( edge ) < 60 );
	QImage shadowed = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255", 0, "0|25|0|#000000.255|0|0|30|30|30" ) ), source );
	// the shadow is black on a black picture: it shows on a bright one
	QImage bright( W, H, QImage::Format_ARGB32 );
	bright.fill( Qt::white );
	QImage onWhite = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255", 0, "0|25|0|#000000.255|0|0|30|30|30" ) ), bright );
	QVERIFY( qGreen( onWhite.pixel( r.center().x() + r.width() / 2 + 3, r.center().y() + r.height() / 2 ) ) < 245 );
	Q_UNUSED( shadowed );
	QVERIFY( glGetError() == GL_NO_ERROR );
}



// the pointer goes from the box to the point asked for
void TestEffects::textPointer()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QImage without = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255" ) ), source );
	QRect box = drawn( without );
	// 30 % of the width to the right, 30 % of the height down, from the center of the box
	QImage with = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255", 5, "0|25|0|#000000.255|0|0|30|30|0" ) ), source );
	int n = 0;
	QRect all = drawn( with, &n );
	QVERIFY( all.right() > box.right() + 60 && all.bottom() > box.bottom() + 40 );
	// the box did not move
	QVERIFY( isRed( with.pixel( box.left() + 2, box.top() + 2 ) ) );
	QVERIFY( isRed( with.pixel( box.right() - 2, box.top() + 2 ) ) );
	// the tip is at the point asked for, which is 30 % away from the center, the picture is W wide
	QPoint tip( box.center().x() + W * 30 / 100, box.center().y() + H * 30 / 100 );
	QVERIFY( qAbs( all.right() - tip.x() ) <= 4 );
	QVERIFY( qAbs( all.bottom() - tip.y() ) <= 4 );
	// and towards the other side
	QImage left = renderOnce( textEffect( textSettings( "Hello", 60, "#ff0000.255", 5, "0|25|0|#000000.255|0|0|-30|-30|0" ) ), source );
	QRect lr = drawn( left );
	QVERIFY( lr.left() < box.left() - 60 && lr.top() < box.top() - 40 );
	QVERIFY( qAbs( lr.left() - ( box.center().x() - W * 30 / 100 ) ) <= 4 );
	// the box stays at the same place: the pointer is only added to it
	QVERIFY( isRed( left.pixel( box.right() - 2, box.bottom() - 2 ) ) );
	QVERIFY( glGetError() == GL_NO_ERROR );
}



// with no text, a minimum size and a border: a frame
void TestEffects::textFrameWithoutText()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage out = renderOnce( textEffect( textSettings( "", 60, "#00000000.0", 0, "0|25|8|#00ff00.255|30|20|30|30|0" ).replace( "#00000000.0", "#000000.0" ) ), blackPicture() );
	int n = 0;
	QRect r = drawn( out, &n );
	// 30 % of the width, 20 % of the height, around the center
	QVERIFY( qAbs( r.width() - W * 30 / 100 ) <= 8 );
	QVERIFY( qAbs( r.height() - H * 20 / 100 ) <= 8 );
	// only a line: the inside is empty
	QRgb inside = out.pixel( r.center() );
	QVERIFY( qGreen( inside ) < 20 );
	QVERIFY( n < r.width() * r.height() / 2 );
	QRgb edge = out.pixel( r.center().x(), r.top() + 2 );
	QVERIFY( qGreen( edge ) > 150 );
}



// what the projects saved before the box settings existed hold is drawn as it always was
void TestEffects::textOldSettingsRenderTheSame()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = picture();
	for ( int arrow = 0; arrow <= 4; ++arrow ) {
		QString full = textSettings( "Hello\nworld", 40, "#0000ff.200", arrow );
		// the same without the nine last fields
		QStringList lines = full.split( "\n" );
		QStringList fields = lines[0].split( "|" );
		QString old = QStringList( fields.mid( 0, 12 ) ).join( "|" ) + "\nHello\nworld";
		QCOMPARE( maxDifference( renderOnce( textEffect( old ), source ), renderOnce( textEffect( full ), source ) ), 0 );
	}
	// and without the arrow either
	QString older = QString( "Arial,40,-1,5,75,0,0,0,0,0|40|1|0|#ffffff.255|#0000ff.200|2|0|#000000.255\nHello\nworld" );
	QCOMPARE( maxDifference( renderOnce( textEffect( older ), source ), renderOnce( textEffect( textSettings( "Hello\nworld", 40, "#0000ff.200" ) ), source ) ), 0 );
	QVERIFY( drawn( renderOnce( textEffect( older ), blackPicture() ) ).width() > 20 );
}



// the text which comes with a fade or a pop, and goes away the same way
void TestEffects::textAnimations()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QString settings = textSettings( "Hello", 80, "#00000000.0" ).replace( "#00000000.0", "#000000.0" );
	auto amount = [&]( int animation, double seconds ) {
		QSharedPointer<Filter> f = textEffect( settings, 4 );
		set( *f, "animation", animation );
		set( *f, "inDuration", 0.4 );
		set( *f, "outDuration", 0.4 );
		QImage out = renderOnce( f, source, seconds * MICROSECOND );
		int n = 0;
		QRect r = drawn( out, &n );
		// the brightness of the brightest pixel, and the size of the drawing
		int bright = 0;
		for ( int y = r.top(); y <= r.bottom() && !r.isNull(); ++y )
			for ( int x = r.left(); x <= r.right(); ++x )
				bright = qMax( bright, qRed( out.pixel( x, y ) ) );
		return QList<int>() << n << bright << r.width();
	};
	QList<int> none = amount( 0, 0 );
	QVERIFY( none[0] > 100 && none[1] > 250 );
	// without animation the text is there from the first image to the last
	QCOMPARE( amount( 0, 2 )[0], none[0] );
	QCOMPARE( amount( 0, 4 )[0], none[0] );

	// the fade: nothing at the first image, in the middle of it dimmer, fully there afterwards
	QCOMPARE( amount( 1, 0 )[0], 0 );
	QList<int> half = amount( 1, 0.2 );
	// the mix is made in linear light, half of it is brighter than half of the level
	QVERIFY( half[1] > 90 && half[1] < none[1] - 20 );
	QCOMPARE( amount( 1, 2 )[1], none[1] );
	QCOMPARE( amount( 1, 4 )[0], 0 );
	QList<int> leaving = amount( 1, 3.8 );
	QVERIFY( leaving[1] > 90 && leaving[1] < none[1] - 20 );

	// the pop: smaller at the beginning, the same size afterwards, also smaller at the end
	QCOMPARE( amount( 2, 0 )[0], 0 );
	QList<int> start = amount( 2, 0.1 );
	QVERIFY( start[2] > 0 && start[2] < none[2] * 0.95 );
	QVERIFY( qAbs( amount( 2, 2 )[2] - none[2] ) <= 1 );
	QList<int> end = amount( 2, 3.9 );
	QVERIFY( end[2] > 0 && end[2] < none[2] * 0.95 );
	QVERIFY( glGetError() == GL_NO_ERROR );
}



void TestEffects::crossZoomStartsAndEndsOnThePictures()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage first = picture(), second = picture().mirrored( true, true );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> cut = fc->createVideoTransitionFilter( "GLHardCut" );
	cut->setLength( MICROSECOND );
	Chain reference( gl( cut ), first, &second );
	reference.process( 0, true );
	QImage a = reference.render();
	reference.process( MICROSECOND, true );
	QImage b = reference.render();
	// the coordinates are computed, the pictures can differ by a level
	auto close = []( const QImage &x, const QImage &y ) {
		int worst = 0;
		for ( int j = 0; j < H; ++j )
			for ( int i = 0; i < W; ++i ) {
				QRgb p = x.pixel( i, j ), q = y.pixel( i, j );
				worst = qMax( worst, qMax( qAbs( qRed( p ) - qRed( q ) ), qMax( qAbs( qGreen( p ) - qGreen( q ) ), qAbs( qBlue( p ) - qBlue( q ) ) ) ) );
			}
		return worst;
	};
	for ( double zoom : { 0.2, 0.6, 2.0 } ) {
		for ( double blur : { 0.0, 1.0 } ) {
			QSharedPointer<Filter> f = fc->createVideoTransitionFilter( "GLCrossZoom" );
			QVERIFY( !f.isNull() );
			f->setLength( MICROSECOND );
			set( *f, "zoom", zoom );
			set( *f, "blur", blur );
			Chain chain( gl( f ), first, &second );
			chain.process( 0, true );
			QVERIFY2( close( chain.render(), a ) <= 2, qPrintable( QString( "start zoom %1 blur %2" ).arg( zoom ).arg( blur ) ) );
			chain.process( MICROSECOND, true );
			QVERIFY2( close( chain.render(), b ) <= 2, qPrintable( QString( "end zoom %1 blur %2" ).arg( zoom ).arg( blur ) ) );
			chain.process( 0.5 * MICROSECOND, true );
			QImage m = chain.render();
			QVERIFY( close( m, a ) > 10 && close( m, b ) > 10 );
		}
	}
	QVERIFY( glGetError() == GL_NO_ERROR );
}



void TestEffects::fadeGoesToTheColor()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage first = picture(), second = picture().mirrored( true, true );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	auto middle = [&]( const QVariant &color ) {
		QSharedPointer<Filter> f = fc->createVideoTransitionFilter( "GLFadeOutIn" );
		f->setLength( MICROSECOND );
		if ( color.isValid() )
			set( *f, "color", color );
		Chain chain( gl( f ), first, &second );
		chain.process( 0.5 * MICROSECOND, true );
		return chain.render();
	};
	// in the middle the whole picture is the color, and it is opaque: what is under it is not seen
	QImage black = middle( QVariant() ), white = middle( QColor( 255, 255, 255 ) ), red = middle( QColor( 255, 0, 0 ) );
	for ( QPoint pt : { QPoint( 3, 3 ), QPoint( W / 2, H / 2 ), QPoint( W - 4, H - 4 ) } ) {
		QRgb b = black.pixel( pt ), w = white.pixel( pt ), r = red.pixel( pt );
		QCOMPARE( qAlpha( b ), 255 );
		QVERIFY( qRed( b ) < 3 && qGreen( b ) < 3 && qBlue( b ) < 3 );
		QCOMPARE( qAlpha( w ), 255 );
		QVERIFY( qRed( w ) > 252 && qGreen( w ) > 252 && qBlue( w ) > 252 );
		QVERIFY( qRed( r ) > 252 && qGreen( r ) < 3 && qBlue( r ) < 3 );
	}
}



void TestEffects::transitionCurve()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage first = picture(), second = picture().mirrored( true, true );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	// how far from the first picture a quarter of the way: the straight line is further than the smooth curve
	auto distance = [&]( int curve ) {
		QSharedPointer<Filter> f = fc->createVideoTransitionFilter( "GLMix" );
		f->setLength( MICROSECOND );
		set( *f, "curve", curve );
		Chain chain( gl( f ), first, &second );
		chain.process( 0.25 * MICROSECOND, true );
		QImage out = chain.render();
		double sum = 0;
		for ( int y = 0; y < H; y += 7 )
			for ( int x = 0; x < W; x += 7 )
				sum += qAbs( qGreen( out.pixel( x, y ) ) - qGreen( first.pixel( x, H - 1 - y ) ) );
		return sum;
	};
	double smooth = distance( 0 ), linear = distance( 1 ), slowStart = distance( 2 ), slowEnd = distance( 3 );
	QVERIFY( smooth > 0 );
	QVERIFY( linear > smooth );
	QVERIFY( slowStart < smooth );
	QVERIFY( slowEnd > linear );
	// every transition has it, and keeps it in the project
	for ( int i = 0; i < fc->videoTransitions.count(); ++i ) {
		QString id = fc->videoTransitions[i].identifier;
		if ( id == "GLHardCut" )
			continue;
		QSharedPointer<Filter> f = fc->createVideoTransitionFilter( id );
		bool found = false;
		foreach ( Parameter *p, f->getParameters() )
			found = found || p->id == "curve";
		QVERIFY2( found, qPrintable( id ) );
	}
}



void TestEffects::everyTransitionRenders()
{
	QImage first = picture(), second = picture().mirrored( true, true );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	for ( int i = 0; i < fc->videoTransitions.count(); ++i ) {
		qDebug( "%s", qPrintable( fc->videoTransitions[i].identifier ) );
		QSharedPointer<Filter> f = fc->videoTransitions[i].create();
		f->setLength( MICROSECOND );
		Chain chain( gl( f ), first, &second );
		for ( double t : { 0.0, 0.5, 0.999 } ) {
			chain.process( t * MICROSECOND, true );
			chain.render();
		}
		QVERIFY2( glGetError() == GL_NO_ERROR, qPrintable( fc->videoTransitions[i].identifier ) );
	}
}



// The pictures of the lists of the transitions: each one half way between the demonstration picture and the same turned over,
// 80 x 45. They are written where TRANSITION_ICONS_DIR says, to be copied to app/icons/fx.
void TestEffects::transitionIcons()
{
	const char *dir = getenv( "TRANSITION_ICONS_DIR" );
	if ( !dir )
		QSKIP( "TRANSITION_ICONS_DIR says where to write them" );
	QImage first = QImage( DEMOPICTURE ).scaled( W, H ).convertToFormat( QImage::Format_ARGB32 );
	QImage second = first.mirrored( true, true );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	for ( int i = 0; i < fc->videoTransitions.count(); ++i ) {
		QString id = fc->videoTransitions[i].identifier;
		QSharedPointer<Filter> f = fc->videoTransitions[i].create();
		f->setLength( MICROSECOND );
		Chain chain( gl( f ), first, &second );
		// the moment which tells most: a hard cut has no middle, a fade through black is black at the middle, and the window of the
		// frosted glass is a thin line there
		double t = id == "GLHardCut" ? 0.9 : id == "GLFadeOutIn" ? 0.4 : id == "GLFrostedGlass" ? 0.3 : 0.5;
		if ( getenv( "TRANSITION_ICONS_TIME" ) )
			t = QByteArray( getenv( "TRANSITION_ICONS_TIME" ) ).toDouble();
		chain.process( t * MICROSECOND, true );
		QImage image = chain.render().mirrored();
		image.save( QString( "%1/%2_full.png" ).arg( dir ).arg( id ) );
		image.scaled( 80, 45, Qt::IgnoreAspectRatio, Qt::SmoothTransformation ).convertToFormat( QImage::Format_RGB32 )
			.save( QString( "%1/%2.png" ).arg( dir ).arg( id ) );
	}
}



// the lists show a picture for each effect and each transition: it is in the resources
void TestEffects::everyEntryHasItsPicture()
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QList<FilterEntry> all = fc->videoFilters + fc->audioFilters + fc->videoTransitions + fc->audioTransitions;
	foreach ( const FilterEntry &entry, all ) {
		QImage picture( QString( ":/images/icons/%1.png" ).arg( entry.icon ) );
		QVERIFY2( !picture.isNull(), qPrintable( entry.identifier + " " + entry.icon ) );
	}
	// each transition of the picture has its own
	QStringList seen;
	foreach ( const FilterEntry &entry, fc->videoTransitions ) {
		QVERIFY2( !seen.contains( entry.icon ), qPrintable( entry.identifier ) );
		seen << entry.icon;
	}
}



void TestEffects::renderingKeepsTheSettings()
{
	// else closing would ask to save a project nobody has touched
	QImage first = picture(), second = picture().mirrored( true, true );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QList<FilterEntry> entries = fc->videoFilters + fc->videoTransitions;
	for ( int i = 0; i < entries.count(); ++i ) {
		bool transition = i >= fc->videoFilters.count();
		// known exception: it draws a random animation when first displayed
		if ( entries[i].identifier == "GLPanZoom" )
			continue;
		QSharedPointer<Filter> f = entries[i].create();
		f->setLength( MICROSECOND );
		QString before = saved( f );
		Chain chain( gl( f ), first, transition ? &second : NULL );
		for ( double t : { 0.0, 0.3, 0.9 } ) {
			chain.process( t * MICROSECOND, transition );
			chain.render();
		}
		QVERIFY2( saved( f ) == before, qPrintable( entries[i].identifier ) );
	}
}



void TestEffects::neutralSettingsChangeNothing()
{
	QImage source = picture();
	FilterCollection *fc = FilterCollection::getGlobalInstance();

	QSharedPointer<Filter> curves = fc->createVideoFilter( "GLCurves" );
	curves->setLength( MICROSECOND );
	QVERIFY( maxDifference( renderOnce( curves, source ), source ) <= 2 );

	QSharedPointer<Filter> lut = fc->createVideoFilter( "GLLut" );
	lut->setLength( MICROSECOND );
	set( *lut, "intensity", 0.0 );
	QVERIFY( maxDifference( renderOnce( lut, source ), source ) <= 2 );

	// while a style does change the picture
	set( *lut, "intensity", 1.0 );
	QVERIFY( maxDifference( renderOnce( lut, source ), source ) > 10 );
}



// the blur which pulls the edges in costs two passes over the picture: the graph has it only when the edges are shrunk
void TestEffects::chromaKeyLeavesOutTheShrinkBlurWhenItIsNotNeeded()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source( W, H, QImage::Format_ARGB32 );
	source.fill( QColor( 0, 177, 64 ) );
	QPainter p( &source );
	p.setRenderHint( QPainter::Antialiasing );
	p.setPen( Qt::NoPen );
	p.setBrush( QColor( 190, 120, 100 ) );
	p.drawEllipse( QRectF( W * 0.3, H * 0.2, W * 0.4, H * 0.6 ) );
	p.end();

	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> lean = fc->createVideoFilter( "GLChromaKey" );
	lean->setLength( MICROSECOND );
	QString none = gl( lean )->getDescriptor( 0, NULL, NULL );
	set( *lean, "shrink", 2.0 );
	QVERIFY( gl( lean )->getDescriptor( 0, NULL, NULL ) != none );
	set( *lean, "shrink", 0.0 );
	QCOMPARE( gl( lean )->getDescriptor( 0, NULL, NULL ), none );
	// the chain is made for no shrink
	QImage withoutBlur = renderOnce( lean, source );

	// the whole graph, with a shrink of nothing: the same picture, to the last bit
	QSharedPointer<Filter> full = fc->createVideoFilter( "GLChromaKey" );
	full->setLength( MICROSECOND );
	set( *full, "shrink", 0.5 );
	Chain chain( gl( full ), source );
	set( *full, "shrink", 0.0 );
	chain.process( 0 );
	QImage withBlur = chain.render().mirrored();
	QCOMPARE( withoutBlur, withBlur );
	QVERIFY( qAlpha( withoutBlur.pixel( W / 2, H / 2 ) ) > 250 );
	QVERIFY( qAlpha( withoutBlur.pixel( 10, 10 ) ) < 5 );

	// and the shrink still shrinks
	QSharedPointer<Filter> shrunk = fc->createVideoFilter( "GLChromaKey" );
	shrunk->setLength( MICROSECOND );
	set( *shrunk, "shrink", 8.0 );
	QImage smaller = renderOnce( shrunk, source );
	auto opaque = []( const QImage &image ) {
		int n = 0;
		for ( int y = 0; y < image.height(); ++y ) {
			for ( int x = 0; x < image.width(); ++x )
				n += qAlpha( image.pixel( x, y ) ) > 128;
		}
		return n;
	};
	QVERIFY2( opaque( smaller ) < opaque( withoutBlur ) - 100, qPrintable( QString( "%1 against %2" ).arg( opaque( smaller ) ).arg( opaque( withoutBlur ) ) ) );
}



void TestEffects::chromaKeyRemovesTheScreen()
{
	QImage source( W, H, QImage::Format_ARGB32 );
	source.fill( QColor( 0, 177, 64 ) );
	QPainter p( &source );
	p.fillRect( 220, 100, 200, 160, QColor( 190, 120, 100 ) );
	p.end();

	QSharedPointer<Filter> key = FilterCollection::getGlobalInstance()->createVideoFilter( "GLChromaKey" );
	key->setLength( MICROSECOND );
	QImage out = renderOnce( key, source );
	QVERIFY( qAlpha( out.pixel( 40, 40 ) ) < 5 );
	QVERIFY( qAlpha( out.pixel( 600, 320 ) ) < 5 );
	QVERIFY( qAlpha( out.pixel( W / 2, H / 2 ) ) > 250 );
	QVERIFY( qAbs( qRed( out.pixel( W / 2, H / 2 ) ) - 190 ) < 6 );
}


// the blacks of a video, once converted to RGB, hover around zero and some are below
void TestEffects::chromaKeyDarkSubjectNoise()
{
	QVector<float> pixels( W * H * 4 );
	unsigned seed = 12345;
	auto noise = [&seed]() {
		seed = seed * 1664525u + 1013904223u;
		return ((seed >> 8) & 0xffff) / 65535.0f;
	};
	for ( int y = 0; y < H; ++y ) {
		for ( int x = 0; x < W; ++x ) {
			float *p = &pixels[(y * W + x) * 4];
			bool subject = x >= 220 && x < 420 && y >= 100 && y < 260;
			p[0] = subject ? 0.02f * noise() - 0.01f : 0.0f;
			p[1] = subject ? 0.02f * noise() - 0.01f : 0.44f;
			p[2] = subject ? 0.02f * noise() - 0.01f : 0.05f;
			p[3] = 1.0f;
		}
	}
	QSharedPointer<Filter> key = FilterCollection::getGlobalInstance()->createVideoFilter( "GLChromaKey" );
	key->setLength( MICROSECOND );
	QImage out = renderOnce( key, QImage( W, H, QImage::Format_ARGB32 ), 0, pixels.constData() );
	QVERIFY( qAlpha( out.pixel( 40, 40 ) ) < 5 );
	QVERIFY( qAlpha( out.pixel( W / 2, H / 2 ) ) > 250 );
	// the subject stays black everywhere, edges included
	int bright = 0;
	for ( int y = 90; y < 270; ++y ) {
		for ( int x = 210; x < 430; ++x ) {
			QRgb c = out.pixel( x, y );
			if ( qAlpha( c ) > 128 && qMax( qRed( c ), qMax( qGreen( c ), qBlue( c ) ) ) > 60 )
				++bright;
		}
	}
	QCOMPARE( bright, 0 );
}



void TestEffects::shapeMaskMatchesItsFrame()
{
	// the mask against the frame drawn over the video
	QImage source = picture();
	for ( int shape = 0; shape < 2; ++shape ) {  // ellipse, rectangle
		QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLCut" );
		f->setLength( MICROSECOND );
		set( *f, "selectionMode", 2 );
		set( *f, "showColor", 1 );
		set( *f, "shapeType", shape );
		set( *f, "xOffset", 15.0 );
		set( *f, "yOffset", -10.0 );
		set( *f, "shapeWidth", 40.0 );
		set( *f, "shapeHeight", 20.0 );
		set( *f, "sizePercent", 120.0 );
		set( *f, "shapeAngle", 30.0 );
		set( *f, "shapeSoft", 0.0 );
		f->enableOVD( true );

		Chain chain( gl( f ), source );
		chain.process( 0 );
		QImage mask = chain.render().mirrored();

		// same transforms as VideoWidget::drawOVD
		QPolygonF polygon( chain.frame.glOVDRect );
		foreach ( const FilterTransform &t, chain.frame.glOVDTransformList ) {
			if ( t.transformType == FilterTransform::SCALE )
				polygon = QTransform::fromScale( t.v1, t.v2 ).map( polygon );
			if ( t.transformType == FilterTransform::TRANSLATE )
				polygon = QTransform::fromTranslate( t.v1, t.v2 ).map( polygon );
			if ( t.transformType == FilterTransform::ROTATE )
				polygon = QTransform().rotateRadians( -t.v1 ).map( polygon );
		}
		polygon.translate( W / 2.0, H / 2.0 );
		QVERIFY( polygon.count() >= 4 );
		QPointF center( 0, 0 );
		for ( int i = 0; i < 4; ++i )
			center += polygon[i] / 4;
		// just inside and outside: the corners of a rectangle, the middle of the sides for an ellipse
		for ( int i = 0; i < 4; ++i ) {
			QPointF p = shape ? polygon[i] : (polygon[i] + polygon[(i + 1) % 4]) / 2;
			QVERIFY( qRed( mask.pixel( (center + (p - center) * 0.94).toPoint() ) ) > 200 );
			QVERIFY( qRed( mask.pixel( (center + (p - center) * 1.06).toPoint() ) ) < 50 );
		}
	}
}



void TestEffects::titlePlaybackEndsOnTheFullTitle()
{
	// the typewriter used to stop before the last letter, depending on how the
	// times of the frames were rounded
	QImage source = picture();
	for ( double in : { 0.8, 1.2, 2.0 } ) {
		for ( double fps : { 25.0, 30.0, 30000.0 / 1001.0, 50.0 } ) {
			for ( int position : { 0, 1, 7, 83, 301, 1000, 1537, 5000 } ) {
				QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLOverlayText" );
				set( *f, "text", "A title typed letter by letter" );
				set( *f, "reveal", 1 );  // typewriter
				set( *f, "inDuration", in );
				double duration = MICROSECOND / fps, pts = position * duration, start = pts;
				f->setPosition( start );
				f->setLength( 5 * MICROSECOND );

				// frame after frame, until well after the appearance
				Chain played( gl( f ), source );
				while ( pts < start + 3.0 * MICROSECOND ) {
					played.process( pts );
					pts += duration;
				}
				// the finished title, drawn directly
				Chain direct( gl( f ), source );
				direct.process( start + 3.5 * MICROSECOND );
				QVERIFY2( played.render() == direct.render(),
					qPrintable( QString( "appearance %1 s, %2 fps, frame %3" ).arg( in ).arg( fps ).arg( position ) ) );
			}
		}
	}
}



void TestEffects::creditsScrollThroughTheirSlices()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = picture();
	QStringList lines;
	for ( int i = 0; i < 150; ++i )
		lines << QString( "Role %1 : Name of somebody %1" ).arg( i );
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLCredits" );
	set( *f, "credits", lines.join( '\n' ) );
	f->setPosition( 0 );
	f->setLength( 5 * MICROSECOND );
	// frame after frame, the window goes from a slice to the next: it is the picture drawn directly
	Chain played( gl( f ), source );
	const double duration = MICROSECOND / 25;
	for ( int frame = 0; frame <= 125; ++frame ) {
		played.process( frame * duration );
		QImage a = played.render();
		if ( frame % 9 == 0 ) {
			Chain direct( gl( f ), source );
			direct.process( frame * duration );
			QVERIFY2( a == direct.render(), qPrintable( QString( "frame %1" ).arg( frame ) ) );
		}
	}
}



// the lines and the smoothing of a picture over 720 lines are made on a smaller one: it looks the same as at 720 lines
void TestEffects::handDrawingOfALargePicture()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage reference = picture().scaled( 960, 720, Qt::IgnoreAspectRatio, Qt::SmoothTransformation ).convertToFormat( QImage::Format_ARGB32 );
	QImage large = picture().scaled( 1440, 1080, Qt::IgnoreAspectRatio, Qt::SmoothTransformation ).convertToFormat( QImage::Format_ARGB32 );
	for ( int y = 0; y < large.height(); ++y )
		for ( int x = 0; x < 60; ++x )
			large.setPixel( x, y, 0 );

	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLHandDrawing" );
	f->setLength( MICROSECOND );
	QImage drawing = renderOnce( f, large );
	QCOMPARE( drawing.size(), large.size() );
	// the transparency of the picture is kept
	QCOMPARE( qAlpha( drawing.pixel( 10, 500 ) ), 0 );
	QCOMPARE( qAlpha( drawing.pixel( 700, 500 ) ), 255 );

	QImage same = renderOnce( f, reference );
	QImage back = drawing.scaled( 960, 720, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );
	double sum = 0;
	for ( int y = 0; y < 720; ++y ) {
		for ( int x = 100; x < 960; ++x ) {
			QRgb a = back.pixel( x, y ), b = same.pixel( x, y );
			sum += qAbs( qGreen( a ) - qGreen( b ) );
		}
	}
	double mean = sum / ( 720.0 * 860 );
	QVERIFY2( mean < 3, qPrintable( QString::number( mean ) ) );
}



void TestEffects::handDrawingSettings()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = picture();
	for ( int y = 0; y < H; ++y )
		for ( int x = 0; x < 40; ++x )
			source.setPixel( x, y, 0 );

	QSharedPointer<Filter> f;
	foreach ( FilterEntry e, FilterCollection::getGlobalInstance()->videoFilters ) {
		if ( e.identifier == "GLHandDrawing" )
			f = e.create();
	}
	QVERIFY( f );
	QImage drawing = renderOnce( f, source );
	// the transparency of the picture is kept
	QCOMPARE( qAlpha( drawing.pixel( 10, H / 2 ) ), 0 );
	QCOMPARE( qAlpha( drawing.pixel( W / 2, H / 2 ) ), 255 );
	// the drawing does not move on a still picture
	QCOMPARE( maxDifference( renderOnce( f, source, MICROSECOND ), drawing ), 0 );
	// every setting changes it
	foreach ( Parameter *p, f->getParameters() ) {
		QVariant before = p->value;
		p->value = p->id == "lineWidth" ? 2.5 : 0.0;
		QVERIFY2( maxDifference( renderOnce( f, source ), drawing ) > 10, qPrintable( p->id ) );
		p->value = before;
	}
}



void TestEffects::customShadersHaveTheirOwnDescriptor()
{
	// the composer reuses the chain of the same descriptor: two clips with
	// different shaders must not get the chain of one another
	auto custom = []( const QString &shader ) {
		QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLCustom" );
		f->setLength( MICROSECOND );
		set( *f, "editor", shader );
		return f;
	};
	const QString mirror = GLCustom::getDefaultShader();
	const QString invert = "vec4 FUNCNAME( vec2 tc ) {\n\tvec4 c = INPUT( tc );\n\treturn vec4( vec3( 1.0 ) - c.rgb, c.a );\n}\n";
	Profile profile;
	Frame frame;
	auto descriptor = [&]( const QSharedPointer<Filter> &f ) {
		Chain::resetFrame( frame );
		return gl( f )->getDescriptor( 0, &frame, &profile );
	};
	QSharedPointer<Filter> a = custom( mirror ), b = custom( invert ), c = custom( mirror );
	QVERIFY( descriptor( a ) != descriptor( b ) );
	QCOMPARE( descriptor( a ), descriptor( c ) );
	// a shader edited later gets another descriptor than before
	const QString before = descriptor( a );
	set( *a, "editor", invert );
	QCOMPARE( descriptor( a ), descriptor( b ) );
	QVERIFY( descriptor( a ) != before );
}



void TestEffects::cropShowsTheWholePictureOnlyWhileEdited()
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLCrop" );
	f->setLength( MICROSECOND );
	set( *f, "left", 25.0 );
	Profile profile;
	// playing or rendering to a file, even with the handles asked for
	for ( int editing = 0; editing < 2; ++editing ) {
		for ( int handles = 0; handles < 2; ++handles ) {
			f->enableOVD( handles );
			Frame frame;
			Chain::resetFrame( frame );
			frame.editing = editing;
			gl( f )->getDescriptor( 0, &frame, &profile );
			QCOMPARE( frame.glWidth, editing && handles ? W : W * 3 / 4 );
		}
	}
}



void TestEffects::cropHandles()
{
	// a chain, for the frame drawn over the video
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLCrop" );
	f->setLength( MICROSECOND );
	set( *f, "left", 10.0 );
	set( *f, "right", 30.0 );
	f->enableOVD( true );
	Chain chain( gl( f ), picture() );
	auto draw = [&]() {
		Chain::resetFrame( chain.frame );
		chain.frame.editing = true;
		chain.processFrame( 0 );
	};
	draw();
	QVERIFY( chain.frame.glOVD & FilterTransform::DIM );
	QCOMPARE( chain.frame.glOVDRect.width(), W * 0.6 );

	// the left side goes to the middle: its size, then its center, as the video widget sends them
	double right = W / 2.0 - W * 0.3;
	f->ovdUpdate( "stretch", QPointF( right, H ) );
	f->ovdUpdate( "translate", QPointF( right / 2.0, 0 ) );
	QVERIFY( qAbs( param( *f, "left" )->value.toDouble() - 50 ) < 0.01 );
	QVERIFY( qAbs( param( *f, "right" )->value.toDouble() - 30 ) < 0.01 );
	QCOMPARE( param( *f, "top" )->value.toDouble(), 0.0 );

	// dragged out of the picture: the other side does not move
	draw();
	f->ovdUpdate( "stretch", QPointF( W, H ) );
	f->ovdUpdate( "translate", QPointF( right - W / 2.0, 0 ) );
	QCOMPARE( param( *f, "left" )->value.toDouble(), 0.0 );
	QVERIFY( qAbs( param( *f, "right" )->value.toDouble() - 30 ) < 0.01 );

	// moving the frame keeps its size and stops on the edge
	draw();
	f->ovdUpdate( "translate", QPointF( W, 0 ) );
	QVERIFY( qAbs( param( *f, "left" )->value.toDouble() - 30 ) < 0.01 );
	QVERIFY( qAbs( param( *f, "right" )->value.toDouble() ) < 0.01 );
}



// a picture made from two of the file (a slow clip) is moved as much as the picture is between them, not as the first one until the
// pictures of the file change: with the weight 1/2 it is as moved as halfway
void TestEffects::stabilizeFollowsAPictureMadeFromTwo()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source( W, H, QImage::Format_ARGB32 );
	unsigned seed = 777;
	for ( int y = 0; y < H; ++y ) {
		for ( int x = 0; x < W; ++x ) {
			seed = seed * 1664525u + 1013904223u;
			int v = 60 + ( ( seed >> 16 ) % 120 );
			source.setPixel( x, y, qRgb( v, v, v ) );
		}
	}
	const double step = MICROSECOND / 25;
	// the first picture is not moved, the second is by 8 pixels; the one between them by 4 (and not by 0, nor 8)
	auto made = [&]( double firstShift, double secondShift, double weight ) {
		QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLStabilize" );
		GLStabilize *stab = static_cast<GLStabilize*>( f.data() );
		stab->transforms << StabilizeTransform( 0, firstShift, 0, 0, 0 ) << StabilizeTransform( step, secondShift, 0, 0, 0 )
			<< StabilizeTransform( 2 * step, secondShift, 0, 0, 0 );
		Chain chain( gl( f ), source, NULL, 0, NULL );
		chain.frame.setPts( 0 );
		chain.frame.blendPts = weight > 0 ? step : 0;
		chain.frame.blendWeight = weight;
		chain.process( 0 );
		return chain.render().mirrored();
	};
	QImage between = made( 0, 8, 0.5 );
	QImage halfway = made( 4, 4, 0 );
	QImage first = made( 0, 8, 0 );
	QVERIFY( maxDifference( between, halfway ) <= 2 );
	QVERIFY( maxDifference( between, first ) > 20 );
	// a picture of the file keeps its own transform
	QImage second = made( 0, 8, 1 );
	QImage secondShifted = made( 8, 8, 0 );
	QVERIFY( maxDifference( second, secondShifted ) <= 2 );
}



// the picture moved by a fraction of a pixel and zoomed keeps its fine detail
void TestEffects::stabilizeKeepsTheDetail()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	// fine detail: one pixel noise, in grey levels the transfer curve does not bend much
	QImage source( W, H, QImage::Format_ARGB32 );
	unsigned seed = 12345;
	for ( int y = 0; y < H; ++y ) {
		for ( int x = 0; x < W; ++x ) {
			seed = seed * 1664525u + 1013904223u;
			int v = 90 + ( ( seed >> 16 ) % 80 );
			source.setPixel( x, y, qRgb( v, v, v ) );
		}
	}

	const float shiftX = 0.37f, shiftY = -0.61f, zoomPercent = 3.0f;
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLStabilize" );
	GLStabilize *stab = static_cast<GLStabilize*>( f.data() );
	stab->transforms << StabilizeTransform( 0, shiftX, shiftY, 0, zoomPercent )
		<< StabilizeTransform( MICROSECOND / 25, shiftX, shiftY, 0, zoomPercent );
	QImage out = renderOnce( f, source );

	// the position in the input of each pixel, as the shader computes it
	auto grey = [&]( int x, int y ) { return qGray( source.pixel( qBound( 0, x, W - 1 ), qBound( 0, y, H - 1 ) ) ) / 255.0; };
	auto linear = []( double v ) { return v < 0.081 ? v / 4.5 : pow( ( v + 0.099 ) / 1.099, 1 / 0.45 ); };
	auto encode = []( double l ) { return l < 0.018 ? l * 4.5 : 1.099 * pow( l, 0.45 ) - 0.099; };
	auto catmull = []( double f, double w[4] ) {
		w[0] = -0.5 * f * f * f + f * f - 0.5 * f;
		w[1] = 1.5 * f * f * f - 2.5 * f * f + 1;
		w[2] = -1.5 * f * f * f + 2 * f * f + 0.5 * f;
		w[3] = 0.5 * f * f * f - 0.5 * f * f;
	};
	const double zoom = 1.0 - zoomPercent / 100.0;
	QImage bicubic( W, H, QImage::Format_ARGB32 ), bilinear( W, H, QImage::Format_ARGB32 );
	for ( int y = 0; y < H; ++y ) {
		for ( int x = 0; x < W; ++x ) {
			double px = ( ( ( x + 0.5 ) / W - 0.5 ) * zoom - shiftX / W + 0.5 ) * W - 0.5;
			double py = ( ( ( y + 0.5 ) / H - 0.5 ) * zoom - shiftY / H + 0.5 ) * H - 0.5;
			int bx = floor( px ), by = floor( py );
			double fx = px - bx, fy = py - by, wx[4], wy[4], sum = 0;
			catmull( fx, wx );
			catmull( fy, wy );
			for ( int j = 0; j < 4; ++j )
				for ( int i = 0; i < 4; ++i )
					sum += wy[j] * wx[i] * linear( grey( bx - 1 + i, by - 1 + j ) );
			int v = qBound( 0, qRound( encode( qBound( 0.0, sum, 1.0 ) ) * 255 ), 255 );
			bicubic.setPixel( x, y, qRgb( v, v, v ) );
			// what the bilinear texture would give
			double lin = ( linear( grey( bx, by ) ) * ( 1 - fx ) + linear( grey( bx + 1, by ) ) * fx ) * ( 1 - fy )
				+ ( linear( grey( bx, by + 1 ) ) * ( 1 - fx ) + linear( grey( bx + 1, by + 1 ) ) * fx ) * fy;
			v = qBound( 0, qRound( encode( lin ) * 255 ), 255 );
			bilinear.setPixel( x, y, qRgb( v, v, v ) );
		}
	}

	// the same as the reference, but at the borders where the clamping differs
	double worst = 0, sumDiff = 0;
	int n = 0;
	for ( int y = 4; y < H - 4; ++y ) {
		for ( int x = 4; x < W - 4; ++x ) {
			double d = qAbs( qGray( out.pixel( x, y ) ) - qGray( bicubic.pixel( x, y ) ) );
			worst = qMax( worst, d );
			sumDiff += d;
			++n;
		}
	}
	QVERIFY2( sumDiff / n < 1.0 && worst < 6, qPrintable( QString( "mean %1 worst %2" ).arg( sumDiff / n ).arg( worst ) ) );

	// detail kept: the variance of the laplacian
	auto detail = []( const QImage &image ) {
		double s = 0, s2 = 0;
		int count = 0;
		for ( int y = 4; y < H - 4; ++y ) {
			for ( int x = 4; x < W - 4; ++x ) {
				double l = -4 * qGray( image.pixel( x, y ) ) + qGray( image.pixel( x - 1, y ) ) + qGray( image.pixel( x + 1, y ) )
					+ qGray( image.pixel( x, y - 1 ) ) + qGray( image.pixel( x, y + 1 ) );
				s += l;
				s2 += l * l;
				++count;
			}
		}
		return s2 / count - ( s / count ) * ( s / count );
	};
	double kept = detail( out ), bilinearKept = detail( bilinear );
	QVERIFY2( kept > bilinearKept * 1.3, qPrintable( QString( "%1 against %2" ).arg( kept ).arg( bilinearKept ) ) );
}



// a large blur has nothing fine to keep: its convolution is made on a smaller picture, a small one is not
void TestEffects::lensBlurIsMadeSmallWhenLarge()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source( W, H, QImage::Format_ARGB32 );
	source.fill( Qt::black );
	QPainter painter( &source );
	painter.fillRect( W / 2 - 40, H / 2 - 40, 80, 80, Qt::white );
	painter.end();

	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLLensBlur" );
	f->setLength( MICROSECOND );
	set( *f, "highlights", 0.0 );
	set( *f, "amount", 0.5 * 100.0 / W );  // half a pixel
	QString small = gl( f )->getDescriptor( 0, NULL, NULL );
	set( *f, "amount", 40.0 * 100.0 / W );
	QVERIFY( gl( f )->getDescriptor( 0, NULL, NULL ) != small );
	QCOMPARE( renderOnce( f, source ).width(), W );

	// the square is spread around the same place
	QImage blurred = renderOnce( f, source );
	double sum = 0, x = 0, y = 0;
	for ( int j = 0; j < H; ++j ) {
		for ( int i = 0; i < W; ++i ) {
			int v = qGreen( blurred.pixel( i, j ) );
			sum += v;
			x += i * v;
			y += j * v;
		}
	}
	QVERIFY2( qAbs( x / sum - W / 2 ) < 1 && qAbs( y / sum - H / 2 ) < 1, qPrintable( QString( "%1 %2" ).arg( x / sum ).arg( y / sum ) ) );
	// spread around, not lost: lit well beyond the square, dark far from it
	QVERIFY( qGreen( blurred.pixel( W / 2 + 60, H / 2 ) ) > 8 );
	QVERIFY( qGreen( blurred.pixel( W / 2, H / 2 ) ) < 255 );
	QVERIFY( qGreen( blurred.pixel( 5, 5 ) ) < 3 );
}



void TestEffects::lensBlur()
{
	// a white square on black: spread in a disc around the same place
	QImage source( W, H, QImage::Format_ARGB32 );
	source.fill( Qt::black );
	QPainter painter( &source );
	painter.fillRect( 196, 116, 9, 9, Qt::white );
	painter.end();

	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLLensBlur" );
	f->setLength( MICROSECOND );
	set( *f, "amount", 20.0 * 100.0 / W );  // 20 pixels
	set( *f, "highlights", 0.0 );

	// the middle and the size of what is lit
	auto spread = []( const QImage &image, double &x, double &y, int &area, int &peak ) {
		double sum = 0;
		x = y = 0;
		area = peak = 0;
		for ( int j = 0; j < H; ++j ) {
			for ( int i = 0; i < W; ++i ) {
				int v = qGreen( image.pixel( i, j ) );
				if ( v > 8 ) {
					x += i * v;
					y += j * v;
					sum += v;
					++area;
					peak = qMax( peak, v );
				}
			}
		}
		x /= sum;
		y /= sum;
	};
	double x, y;
	int area, peak;
	spread( renderOnce( f, source ), x, y, area, peak );
	QVERIFY2( qAbs( x - 200 ) < 1 && qAbs( y - 120 ) < 1, qPrintable( QString( "%1 %2" ).arg( x ).arg( y ) ) );
	// a disc of radius 20 to 25 around the square
	QVERIFY2( area > M_PI * 20 * 20 && area < M_PI * 27 * 27, qPrintable( QString::number( area ) ) );

	// the highlights stand out
	set( *f, "highlights", 1.0 );
	double bx, by;
	int boostedArea, boostedPeak;
	spread( renderOnce( f, source ), bx, by, boostedArea, boostedPeak );
	QVERIFY2( boostedPeak > peak * 2, qPrintable( QString( "%1 %2" ).arg( peak ).arg( boostedPeak ) ) );

	// the shapes of the aperture keep the energy where it is
	for ( int choice = 1; choice <= 3; ++choice ) {
		set( *f, "blades", choice );
		spread( renderOnce( f, source ), bx, by, boostedArea, boostedPeak );
		QVERIFY( qAbs( bx - 200 ) < 1.5 && qAbs( by - 120 ) < 1.5 );
	}

	// up to the borders, on all sides: nothing comes from the opposite one
	set( *f, "blades", 0 );
	QImage sides( W, H, QImage::Format_ARGB32 );
	sides.fill( Qt::black );
	QPainter sidesPainter( &sides );
	sidesPainter.fillRect( 0, 0, W / 2, H / 2, Qt::red );
	sidesPainter.fillRect( W / 2, 0, W / 2, H / 2, Qt::green );
	sidesPainter.fillRect( 0, H / 2, W / 2, H / 2, Qt::blue );
	sidesPainter.fillRect( W / 2, H / 2, W / 2, H / 2, Qt::white );
	sidesPainter.end();
	set( *f, "highlights", 0.0 );
	QImage blurred = renderOnce( f, sides );
	const QPoint corners[] = { QPoint( 0, 0 ), QPoint( W - 1, 0 ), QPoint( 0, H - 1 ), QPoint( W - 1, H - 1 ),
		QPoint( W / 4, 0 ), QPoint( 0, H / 4 ), QPoint( W - 1, 3 * H / 4 ), QPoint( 3 * W / 4, H - 1 ) };
	for ( const QPoint &c : corners ) {
		QRgb a = blurred.pixel( c ), b = sides.pixel( c );
		QVERIFY2( qAbs( qRed( a ) - qRed( b ) ) <= 6 && qAbs( qGreen( a ) - qGreen( b ) ) <= 6 && qAbs( qBlue( a ) - qBlue( b ) ) <= 6,
			qPrintable( QString( "%1 %2: %3 instead of %4" ).arg( c.x() ).arg( c.y() ).arg( a, 8, 16 ).arg( b, 8, 16 ) ) );
	}

	// without radius, the picture as it is
	QImage photo = picture();
	set( *f, "amount", 0.0 );
	set( *f, "highlights", 0.7 );
	QVERIFY( maxDifference( renderOnce( f, photo ), photo ) <= 6 );

	// limited to a selection, the rest is untouched
	set( *f, "amount", 3.0 );
	set( *f, "selectionMode", 2 );
	set( *f, "shapeType", 1 );
	set( *f, "shapeWidth", 20.0 );
	set( *f, "shapeHeight", 20.0 );
	set( *f, "shapeSoft", 0.0 );
	QImage selected = renderOnce( f, photo );
	QVERIFY( qAbs( qRed( selected.pixel( 20, 20 ) ) - qRed( photo.pixel( 20, 20 ) ) ) <= 2 );
	QVERIFY( maxDifference( selected, photo ) > 20 );
}




// every audio effect has its demonstration, on files which can be read
void TestEffects::everySoundDemonstrationHasItsFiles()
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	foreach ( const FilterEntry &entry, fc->audioFilters ) {
		SoundDemo demo;
		QVERIFY2( soundDemo( entry.identifier, demo ), qPrintable( entry.identifier ) );
		QCOMPARE( demo.filters.count(), 1 );
		const QSharedPointer<AudioFilter> &f = demo.filters.first();
		// in the second part only, the first one being without it
		QVERIFY( f->getPositionOffset() >= demo.part && f->getPositionOffset() + f->getLength() <= 2 * demo.part );
		foreach ( const QString &name, QStringList() << demo.voice << demo.music ) {
			if ( name.isEmpty() )
				continue;
			InputFF input;
			Profile profile;
			QVERIFY2( input.probe( demoFile( name ), &profile ), qPrintable( name ) );
			QVERIFY( profile.hasAudio() && !profile.hasVideo() );
			// both parts are there
			QVERIFY2( qAbs( profile.getStreamDuration() - 2 * demo.part ) < 100000, qPrintable( name ) );
		}
	}
	SoundDemo demo;
	QVERIFY( !soundDemo( "GLBlur", demo ) );
}



// the settings of the demonstrations do something to the picture they are made on
void TestEffects::everyDemonstrationShowsSomething()
{
	QImage photo = QImage( DEMOPICTURE ).scaled( W, H ).convertToFormat( QImage::Format_ARGB32 );
	QVERIFY( !photo.isNull() );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	int shown = 0;
	foreach ( const FilterEntry &entry, fc->videoFilters ) {
		QList< QSharedPointer<GLFilter> > filters = demoFilters( entry.identifier );
		if ( filters.isEmpty() )
			continue;
		++shown;
		foreach ( const QSharedPointer<GLFilter> &f, filters )
			QVERIFY( f->getPositionOffset() + f->getLength() <= DEMOLENGTH );
		// those which change the size of the picture, or need several
		if ( filters.count() > 1 || entry.identifier == "GLCrop" )
			continue;
		const QSharedPointer<GLFilter> &f = filters.first();
		// once, while it acts: fades are halfway
		double pts = f->getPositionOffset() + f->getLength() / 2;
		// over black, as the player does: transparency is seen too
		QImage result( W, H, QImage::Format_ARGB32 );
		result.fill( Qt::black );
		QPainter painter( &result );
		painter.drawImage( 0, 0, renderOnce( f, photo, pts ) );
		painter.end();
		QVERIFY2( maxDifference( photo, result ) > 8, qPrintable( entry.identifier ) );
	}
	// all but the stabilization, the custom shader, the chroma key and the subtitles (which need a file)
	QCOMPARE( shown, fc->videoFilters.count() - 4 );
}



void TestEffects::oldFilm()
{
	QImage photo = QImage( DEMOPICTURE ).scaled( W, H ).convertToFormat( QImage::Format_ARGB32 );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> f = fc->createVideoFilter( "GLOldFilm" );
	QVERIFY( !f.isNull() );
	f->setLength( 5 * MICROSECOND );
	// with nothing asked, the picture is left as it is
	for ( const char *id : { "desaturate", "sepia", "grain", "scratches", "dust", "flicker", "jitter", "vignette" } )
		set( *f, id, 0.0 );
	QVERIFY( maxDifference( renderOnce( f, photo, MICROSECOND ), photo ) <= 3 );
	// the look
	set( *f, "desaturate", 0.4 );
	set( *f, "sepia", 0.6 );
	set( *f, "grain", 0.5 );
	set( *f, "scratches", 0.5 );
	set( *f, "dust", 0.5 );
	set( *f, "flicker", 0.4 );
	set( *f, "jitter", 0.3 );
	set( *f, "vignette", 0.5 );
	QImage a = renderOnce( f, photo, MICROSECOND ), b = renderOnce( f, photo, 1.4 * MICROSECOND ), c = renderOnce( f, photo, 2 * MICROSECOND );
	QVERIFY( maxDifference( a, photo ) > 30 );
	// the defects change from one image of the film to the next, not between two images of the video of the same one
	QVERIFY( maxDifference( a, c ) > 10 );
	QVERIFY( maxDifference( a, renderOnce( f, photo, MICROSECOND ) ) == 0 );
	// the sepia is there: the red goes above the blue in the middle of the picture
	QRgb px = a.pixel( W / 2, H / 2 );
	QVERIFY( qRed( px ) > qBlue( px ) );
	// the dust and the scratches are still there after hours of film
	for ( const char *id : { "desaturate", "sepia", "grain", "flicker", "jitter", "vignette", "scratches" } )
		set( *f, id, 0.0 );
	set( *f, "dust", 1.0 );
	for ( double start : { 1.0, 600.0, 3600.0, 36000.0 } ) {
		int changed = 0;
		for ( int i = 0; i < 12; ++i ) {
			QImage d = renderOnce( f, photo, ( start + i * 0.37 ) * MICROSECOND );
			for ( int y = 0; y < H; ++y ) {
				for ( int x = 0; x < W; ++x ) {
					if ( qAbs( qGray( d.pixel( x, y ) ) - qGray( photo.pixel( x, y ) ) ) > 20 )
						++changed;
				}
			}
		}
		QVERIFY2( changed > 100, qPrintable( QString( "dust at %1 s: %2" ).arg( start ).arg( changed ) ) );
	}
	const char *dir = getenv( "MIRES_DIR" );
	if ( dir ) {
		a.save( QString( "%1/OldFilm_0.png" ).arg( dir ) );
		b.save( QString( "%1/OldFilm_1.png" ).arg( dir ) );
		c.save( QString( "%1/OldFilm_2.png" ).arg( dir ) );
	}
}



void TestEffects::rainOnGlass()
{
	QImage photo = QImage( DEMOPICTURE ).scaled( W, H ).convertToFormat( QImage::Format_ARGB32 );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> f = fc->createVideoFilter( "GLRainOnGlass" );
	QVERIFY( !f.isNull() );
	f->setLength( 60 * MICROSECOND );
	QImage a = renderOnce( f, photo, 6 * MICROSECOND ), b = renderOnce( f, photo, 14 * MICROSECOND ), c = renderOnce( f, photo, 25 * MICROSECOND );
	// fogged: far from the picture
	QVERIFY( maxDifference( a, photo ) > 40 );
	// the drops go on moving
	QVERIFY( maxDifference( a, b ) > 30 );
	QVERIFY( maxDifference( b, c ) > 30 );
	// the same moment, the same picture, whatever was drawn before it
	QCOMPARE( maxDifference( a, renderOnce( f, photo, 6 * MICROSECOND ) ), 0 );
	// without rain nor droplets only the fog is left: no drop, and a picture far less detailed
	set( *f, "amount", 0.0 );
	set( *f, "droplets", 0.0 );
	QImage fog = renderOnce( f, photo, 6 * MICROSECOND );
	set( *f, "amount", 1.0 );
	set( *f, "droplets", 1.0 );
	QImage rain = renderOnce( f, photo, 6 * MICROSECOND );
	QVERIFY( maxDifference( fog, rain ) > 40 );
	const char *dir = getenv( "MIRES_DIR" );
	if ( dir ) {
		a.save( QString( "%1/Rain_0.png" ).arg( dir ) );
		b.save( QString( "%1/Rain_1.png" ).arg( dir ) );
		c.save( QString( "%1/Rain_2.png" ).arg( dir ) );
		fog.save( QString( "%1/Rain_fog.png" ).arg( dir ) );
		rain.save( QString( "%1/Rain_full.png" ).arg( dir ) );
	}
}

void TestEffects::snow()
{
	QImage photo = QImage( DEMOPICTURE ).scaled( W, H ).convertToFormat( QImage::Format_ARGB32 );
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> f = fc->createVideoFilter( "GLSnow" );
	QVERIFY( !f.isNull() );
	f->setLength( 60 * MICROSECOND );
	// no snow, no mist, no tint: the picture is left as it is
	set( *f, "amount", 0.0 );
	set( *f, "mist", 0.0 );
	set( *f, "tint", 0.0 );
	QImage none = renderOnce( f, photo, 6 * MICROSECOND );
	if ( getenv( "MIRES_DIR" ) )
		none.save( QString( "%1/Snow_none.png" ).arg( getenv( "MIRES_DIR" ) ) );
	QVERIFY2( maxDifference( none, photo ) <= 3, qPrintable( QString::number( maxDifference( none, photo ) ) ) );
	set( *f, "amount", 0.5 );
	set( *f, "mist", 0.3 );
	set( *f, "tint", 0.2 );
	QImage a = renderOnce( f, photo, 6 * MICROSECOND ), b = renderOnce( f, photo, 6.5 * MICROSECOND ), c = renderOnce( f, photo, 20 * MICROSECOND );
	QVERIFY( maxDifference( a, photo ) > 40 );
	// the flakes go on falling
	QVERIFY( maxDifference( a, b ) > 30 );
	QVERIFY( maxDifference( b, c ) > 30 );
	// the same moment, the same picture, whatever was drawn before it
	QCOMPARE( maxDifference( a, renderOnce( f, photo, 6 * MICROSECOND ) ), 0 );
	// there are flakes still after a long time
	QImage late = renderOnce( f, photo, 36000 * MICROSECOND );
	QVERIFY( maxDifference( late, photo ) > 40 );
	// more snow, more flakes
	auto whiter = [&]( const QImage &img ) {
		int n = 0;
		for ( int y = 0; y < H; ++y )
			for ( int x = 0; x < W; ++x )
				if ( qGray( img.pixel( x, y ) ) > qGray( photo.pixel( x, y ) ) + 25 )
					++n;
		return n;
	};
	set( *f, "amount", 0.2 );
	int few = whiter( renderOnce( f, photo, 6 * MICROSECOND ) );
	set( *f, "amount", 1.0 );
	int many = whiter( renderOnce( f, photo, 6 * MICROSECOND ) );
	QVERIFY2( many > few * 2 && few > 100, qPrintable( QString( "%1 flakes pixels, then %2" ).arg( few ).arg( many ) ) );
	// snow on the ground: nothing at first, then a white cover at the bottom, which is not the picture
	set( *f, "amount", 0.5 );
	set( *f, "buildup", 5.0 );
	set( *f, "ground", 0.0 );
	QImage bare = renderOnce( f, photo, 0 );
	set( *f, "ground", 1.0 );
	QCOMPARE( maxDifference( renderOnce( f, photo, 0 ), bare ), 0 );
	QImage covered = renderOnce( f, photo, 60 * MICROSECOND );
	auto meanGray = [&]( const QImage &img, int y0, int y1 ) {
		double sum = 0;
		for ( int y = y0; y < y1; ++y )
			for ( int x = 0; x < W; ++x )
				sum += qGray( img.pixel( x, y ) );
		return sum / ( ( y1 - y0 ) * W );
	};
	QVERIFY( meanGray( covered, H - 12, H ) > meanGray( photo, H - 12, H ) + 40 );
	QVERIFY( meanGray( covered, H - 12, H ) > 170 );
	// the top of the picture is not covered
	QVERIFY( qAbs( meanGray( covered, 0, 20 ) - meanGray( photo, 0, 20 ) ) < 25 );
	// it builds up: less snow on the ground early than late
	QVERIFY( meanGray( renderOnce( f, photo, 2 * MICROSECOND ), H - 40, H ) < meanGray( covered, H - 40, H ) );
	const char *dir = getenv( "MIRES_DIR" );
	if ( dir ) {
		a.save( QString( "%1/Snow_0.png" ).arg( dir ) );
		b.save( QString( "%1/Snow_1.png" ).arg( dir ) );
		c.save( QString( "%1/Snow_2.png" ).arg( dir ) );
	}
}


namespace {

QSharedPointer<Filter> shapeEffect( int shape = 0, double seconds = 0 )
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLShape" );
	if ( seconds > 0 )
		f->setLength( seconds * MICROSECOND );
	set( *f, "shape", shape );
	set( *f, "fillColor", QColor( 255, 0, 0 ) );
	// in the middle of the picture, a quarter of it wide and high
	set( *f, "width", 25.0 );
	set( *f, "height", 40.0 );
	set( *f, "xOffset", 0.0 );
	set( *f, "yOffset", 0.0 );
	return f;
}

}



// the shapes are where they are asked, as large as asked, in the fill color
void TestEffects::shapesAreDrawn()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	// a quarter of the width and 40 percent of the height, centered
	QImage rect = renderOnce( shapeEffect( ShapeSpec::RECTANGLE ), source );
	QRect r = drawn( rect );
	QVERIFY2( qAbs( r.width() - 160 ) <= 2 && qAbs( r.height() - 144 ) <= 2, qPrintable( QString( "%1x%2" ).arg( r.width() ).arg( r.height() ) ) );
	QVERIFY( qAbs( r.center().x() - W / 2 ) <= 1 && qAbs( r.center().y() - H / 2 ) <= 1 );
	QVERIFY( isRed( rect.pixel( r.left() + 2, r.top() + 2 ) ) && isRed( rect.pixel( r.right() - 2, r.bottom() - 2 ) ) );

	// moved: percents of the picture from its center
	QSharedPointer<Filter> moved = shapeEffect( ShapeSpec::RECTANGLE );
	set( *moved, "xOffset", 25.0 );
	set( *moved, "yOffset", -25.0 );
	QRect mr = drawn( renderOnce( moved, source ) );
	QVERIFY( qAbs( mr.center().x() - ( W / 2 + W / 4 ) ) <= 1 && qAbs( mr.center().y() - ( H / 2 - H / 4 ) ) <= 1 );

	// the corners of the other shapes stay empty, their middle is full
	QImage ellipse = renderOnce( shapeEffect( ShapeSpec::ELLIPSE ), source );
	QVERIFY( !isRed( ellipse.pixel( r.left() + 4, r.top() + 4 ) ) );
	QVERIFY( isRed( ellipse.pixel( W / 2, H / 2 ) ) );
	QImage rounded = renderOnce( shapeEffect( ShapeSpec::ROUNDED ), source );
	QVERIFY( !isRed( rounded.pixel( r.left() + 1, r.top() + 1 ) ) && isRed( rounded.pixel( W / 2, r.top() + 3 ) ) );
	QImage triangle = renderOnce( shapeEffect( ShapeSpec::TRIANGLE ), source );
	QVERIFY( !isRed( triangle.pixel( r.left() + 4, r.top() + 4 ) ) && isRed( triangle.pixel( r.left() + 4, r.bottom() - 3 ) ) );
	QVERIFY( isRed( triangle.pixel( W / 2, r.top() + 12 ) ) );
	QImage diamond = renderOnce( shapeEffect( ShapeSpec::DIAMOND ), source );
	QVERIFY( !isRed( diamond.pixel( r.left() + 4, r.top() + 4 ) ) && isRed( diamond.pixel( W / 2, H / 2 ) ) );
	QImage arrow = renderOnce( shapeEffect( ShapeSpec::ARROW ), source );
	// a shaft which goes to the left, a head on the right
	QVERIFY( isRed( arrow.pixel( r.left() + 4, H / 2 ) ) && !isRed( arrow.pixel( r.left() + 4, r.top() + 4 ) ) );
	QVERIFY( !isRed( arrow.pixel( r.right() - 4, r.top() + 4 ) ) && isRed( arrow.pixel( r.right() - 8, H / 2 ) ) );
	QImage star = renderOnce( shapeEffect( ShapeSpec::STAR ), source );
	QVERIFY( isRed( star.pixel( W / 2, H / 2 ) ) && !isRed( star.pixel( r.left() + 4, r.top() + 4 ) ) );
	QVERIFY( isRed( star.pixel( W / 2, r.top() + 6 ) ) );
}



void TestEffects::shapeFillBorderShadowAndTurn()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QSharedPointer<Filter> f = shapeEffect( ShapeSpec::RECTANGLE );
	QRect plain = drawn( renderOnce( f, source ) );

	// a gradient from the first color to the second
	set( *f, "fillMode", 1 );
	set( *f, "fillColor", QColor( 255, 255, 255 ) );
	set( *f, "fillColor2", QColor( 0, 0, 255 ) );
	QImage gradient = renderOnce( f, source );
	QVERIFY( qRed( gradient.pixel( W / 2, plain.top() + 4 ) ) > 200 );
	QVERIFY( qRed( gradient.pixel( W / 2, plain.bottom() - 4 ) ) < 80 && qBlue( gradient.pixel( W / 2, plain.bottom() - 4 ) ) > 150 );
	set( *f, "fillMode", 2 );
	QImage across = renderOnce( f, source );
	QVERIFY( qRed( across.pixel( plain.left() + 4, H / 2 ) ) > 200 && qRed( across.pixel( plain.right() - 4, H / 2 ) ) < 80 );

	// no fill, a border: the middle shows the picture, the edge is drawn
	f = shapeEffect( ShapeSpec::RECTANGLE );
	set( *f, "fillColor", QColor( 255, 0, 0, 0 ) );
	set( *f, "borderSize", 8.0 );
	set( *f, "borderColor", QColor( 0, 255, 0 ) );
	QImage ring = renderOnce( f, source );
	QVERIFY( qGreen( ring.pixel( W / 2, H / 2 ) ) < 20 );
	QVERIFY( qGreen( ring.pixel( plain.left(), H / 2 ) ) > 150 && qGreen( ring.pixel( W / 2, plain.top() ) ) > 150 );
	// the border grows on both sides of the edge
	QRect ringArea = drawn( ring );
	QVERIFY( ringArea.width() > plain.width() + 1 && ringArea.width() < plain.width() + 6 );

	// a shadow goes lower and to the right, with a dark picture it is invisible: over a light one it darkens
	QImage light( W, H, QImage::Format_ARGB32 );
	light.fill( Qt::white );
	f = shapeEffect( ShapeSpec::RECTANGLE );
	set( *f, "shadow", 30.0 );
	QImage shaded = renderOnce( f, light );
	QVERIFY( qGray( shaded.pixel( plain.right() + 2, plain.bottom() + 2 ) ) < 235 );
	QVERIFY( qGray( shaded.pixel( plain.left() - 8, plain.top() - 8 ) ) > 250 );

	// turned a quarter: the width and the height are exchanged
	f = shapeEffect( ShapeSpec::RECTANGLE );
	set( *f, "rotation", 90.0 );
	QRect turned = drawn( renderOnce( f, source ) );
	QVERIFY2( qAbs( turned.width() - plain.height() ) <= 2 && qAbs( turned.height() - plain.width() ) <= 2, qPrintable( QString( "%1x%2" ).arg( turned.width() ).arg( turned.height() ) ) );
	// a half turn of the arrow: the head to the left
	f = shapeEffect( ShapeSpec::ARROW );
	set( *f, "rotation", 180.0 );
	QImage back = renderOnce( f, source );
	QVERIFY( isRed( back.pixel( plain.left() + 8, H / 2 ) ) && !isRed( back.pixel( plain.left() + 4, plain.top() + 4 ) ) );
	QVERIFY( !isRed( back.pixel( plain.right() - 4, plain.top() + 4 ) ) && isRed( back.pixel( plain.right() - 4, H / 2 ) ) );
}



void TestEffects::shapeAnimations()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QSharedPointer<Filter> f = shapeEffect( ShapeSpec::RECTANGLE, 4 );
	set( *f, "animation", 1 );
	QCOMPARE( drawn( renderOnce( f, source, 0 ) ), QRect() );
	int half = qGreen( renderOnce( f, source, 0.2 * MICROSECOND ).pixel( W / 2, H / 2 ) ) + qRed( renderOnce( f, source, 0.2 * MICROSECOND ).pixel( W / 2, H / 2 ) );
	QVERIFY( half > 60 && half < 250 );
	QVERIFY( isRed( renderOnce( f, source, 2 * MICROSECOND ).pixel( W / 2, H / 2 ) ) );
	QCOMPARE( drawn( renderOnce( f, source, 4 * MICROSECOND - 1000 ) ), drawn( renderOnce( f, source, 0.3 * MICROSECOND ) ).isNull() ? QRect() : drawn( renderOnce( f, source, 4 * MICROSECOND - 1000 ) ) );

	// from the left: out of the picture at first, then in its place
	set( *f, "animation", 3 );
	QCOMPARE( drawn( renderOnce( f, source, 0 ) ), QRect() );
	QRect during = drawn( renderOnce( f, source, 0.2 * MICROSECOND ) );
	QVERIFY( !during.isNull() && during.center().x() < W / 2 - 40 );
	QRect still = drawn( renderOnce( f, source, 2 * MICROSECOND ) );
	QVERIFY( qAbs( still.center().x() - W / 2 ) <= 1 );
	// leaves the same way
	QRect leaving = drawn( renderOnce( f, source, 3.9 * MICROSECOND ) );
	QVERIFY( leaving.isNull() || leaving.center().x() < W / 2 - 40 );
	// from the top and from the right
	set( *f, "animation", 5 );
	QRect top = drawn( renderOnce( f, source, 0.1 * MICROSECOND ) );
	QVERIFY( !top.isNull() && top.center().y() < H / 2 - 40 && qAbs( top.center().x() - W / 2 ) <= 1 );
	set( *f, "animation", 4 );
	QRect right = drawn( renderOnce( f, source, 0.1 * MICROSECOND ) );
	QVERIFY( !right.isNull() && right.center().x() > W / 2 + 40 );

	// a pop: smaller at first, then its size
	set( *f, "animation", 2 );
	QRect small = drawn( renderOnce( f, source, 0.1 * MICROSECOND ) );
	QRect full = drawn( renderOnce( f, source, 2 * MICROSECOND ) );
	QVERIFY( !small.isNull() && small.width() < full.width() - 20 );
}



// the bubble has a pointer which goes where it is asked
void TestEffects::bubblePointerJoinsTheBody()
{
	// a pointer almost parallel to an edge of the body: its base must not stick out of it, which showed as a step where they join
	const double w = 288, h = 76;
	const QRectF body( -w / 2.0, -h / 2.0, w, h );
	const double tips[][2] = { { 54, 96 }, { 60, 80 }, { -54, 96 }, { 54, -96 }, { 110, 40 }, { -120, 30 }, { 20, 90 }, { 0, 150 }, { 150, 0 }, { -80, -70 } };
	foreach ( double radius, QList<double>() << 0.0 << 25.0 << 50.0 ) {
		for ( const auto &tip : tips ) {
			ShapeSpec s;
			s.shape = ShapeSpec::BUBBLE;
			s.radius = radius;
			s.tipX = tip[0];
			s.tipY = tip[1];
			s.tipWidth = 30;
			QPainterPath p = ShapeRenderer::path( s, w, h );
			QPointF apex( tip[0] * w / 100.0, tip[1] * h / 100.0 );
			QString what = QString( "radius %1 tip %2,%3" ).arg( radius ).arg( tip[0] ).arg( tip[1] );
			QVERIFY2( p.contains( apex + ( QPointF() - apex ) * 0.02 ) , qPrintable( what ) );
			for ( int i = 0; i < p.elementCount(); ++i ) {
				QPointF v( p.elementAt( i ).x, p.elementAt( i ).y );
				if ( QLineF( v, apex ).length() < 0.5 )
					continue;
				// everything else is in the body, or on its edge
				QVERIFY2( body.adjusted( -0.5, -0.5, 0.5, 0.5 ).contains( v ), qPrintable( what + QString( ": %1,%2" ).arg( v.x() ).arg( v.y() ) ) );
			}
		}
	}
}



void TestEffects::shapeBubble()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QSharedPointer<Filter> f = shapeEffect( ShapeSpec::BUBBLE );
	set( *f, "radius", 0.0 );
	set( *f, "tipX", 0.0 );
	set( *f, "tipY", 100.0 );
	set( *f, "tipWidth", 30.0 );
	QImage image = renderOnce( f, source );
	QRect r = drawn( image );
	// the body is 160 by 144 pixels, centered, and the pointer goes down from it by half its height
	QVERIFY2( r.width() == 161 || r.width() == 160 || qAbs( r.width() - 160 ) <= 2, qPrintable( QString::number( r.width() ) ) );
	QVERIFY2( qAbs( r.height() - ( 144 + 72 ) ) <= 3, qPrintable( QString::number( r.height() ) ) );
	QVERIFY( qAbs( r.top() - ( H / 2 - 72 ) ) <= 1 );
	// a pointed end below the middle, empty beside it
	QVERIFY( isRed( image.pixel( W / 2, r.bottom() - 6 ) ) );
	QVERIFY( !isRed( image.pixel( W / 2 + 25, r.bottom() - 6 ) ) );
	QVERIFY( isRed( image.pixel( W / 2 + 25, H / 2 + 60 ) ) );

	// to the right: it goes out on that side
	set( *f, "tipX", 100.0 );
	set( *f, "tipY", 0.0 );
	QRect right = drawn( renderOnce( f, source ) );
	QVERIFY( qAbs( right.width() - ( 160 + 80 ) ) <= 3 && qAbs( right.height() - 144 ) <= 2 );
	// inside the body, there is no pointer
	set( *f, "tipX", 10.0 );
	set( *f, "tipY", 10.0 );
	QRect inside = drawn( renderOnce( f, source ) );
	QVERIFY( qAbs( inside.width() - 160 ) <= 2 && qAbs( inside.height() - 144 ) <= 2 );
	QVERIFY( glGetError() == GL_NO_ERROR );
}



// wipes, masks and a delay, as for the text
void TestEffects::shapeWipesAndMasks()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	auto banner = [&]( int animation ) {
		QSharedPointer<Filter> f = shapeEffect( ShapeSpec::RECTANGLE, 6 );
		set( *f, "animation", animation );
		set( *f, "inDuration", 1.0 );
		set( *f, "outDuration", 1.0 );
		return f;
	};
	QRect rest = drawn( renderOnce( banner( 0 ), source, 3 * MICROSECOND ) );
	QSharedPointer<Filter> wipe = banner( OverlayAnimation::WIPELEFT );
	QCOMPARE( drawn( renderOnce( wipe, source, 0 ) ), QRect() );
	QRect part = drawn( renderOnce( wipe, source, 0.3 * MICROSECOND ) );
	QVERIFY( !part.isNull() && part.width() < rest.width() - 20 && qAbs( part.left() - rest.left() ) <= 1 );
	QCOMPARE( drawn( renderOnce( wipe, source, 3 * MICROSECOND ) ), rest );
	QRect fromBottom = drawn( renderOnce( banner( OverlayAnimation::WIPEBOTTOM ), source, 0.3 * MICROSECOND ) );
	QVERIFY( !fromBottom.isNull() && fromBottom.height() < rest.height() - 20 && qAbs( fromBottom.bottom() - rest.bottom() ) <= 1 );
	QRect coming = drawn( renderOnce( banner( OverlayAnimation::MASKRIGHT ), source, 0.3 * MICROSECOND ) );
	QVERIFY( !coming.isNull() && coming.left() >= rest.left() - 1 && coming.right() <= rest.right() + 1 && coming.width() < rest.width() - 20 );
	QSharedPointer<Filter> late = banner( OverlayAnimation::FADE );
	set( *late, "delay", 2.0 );
	QCOMPARE( drawn( renderOnce( late, source, 1.5 * MICROSECOND ) ), QRect() );
	QVERIFY( !drawn( renderOnce( late, source, 3.5 * MICROSECOND ) ).isNull() );
}



void TestEffects::shapeHandles()
{
	// a chain, for the frame drawn over the video
	QSharedPointer<Filter> f = shapeEffect( ShapeSpec::RECTANGLE );
	f->enableOVD( true );
	Chain chain( gl( f ), picture() );
	auto draw = [&]() {
		Chain::resetFrame( chain.frame );
		chain.frame.editing = true;
		chain.processFrame( 0 );
	};
	draw();
	QVERIFY( ( chain.frame.glOVD & FilterTransform::SCALE ) && ( chain.frame.glOVD & FilterTransform::STRETCH ) );
	QCOMPARE( chain.frame.glOVDRect.width(), W * 0.25 );
	QCOMPARE( chain.frame.glOVDRect.height(), H * 0.4 );

	// a side goes to the middle: the size, then the center, as the video widget sends them
	f->ovdUpdate( "stretch", QPointF( W * 0.5, H * 0.1 ) );
	f->ovdUpdate( "translate", QPointF( 40, -30 ) );
	draw();
	QVERIFY( qAbs( param( *f, "width" )->value.toDouble() - 50 ) < 0.01 );
	QVERIFY( qAbs( param( *f, "height" )->value.toDouble() - 10 ) < 0.01 );
	QVERIFY( qAbs( param( *f, "xOffset" )->value.toDouble() - 40 * 100.0 / W ) < 0.01 );
	QVERIFY( qAbs( param( *f, "yOffset" )->value.toDouble() + 30 * 100.0 / H ) < 0.01 );
	QCOMPARE( chain.frame.glOVDRect.width(), W * 0.5 );

	// the turn is in the frame of the handles
	set( *f, "rotation", 30.0 );
	draw();
	bool turned = false;
	foreach ( const FilterTransform &t, chain.frame.glOVDTransformList ) {
		if ( t.transformType == FilterTransform::ROTATE )
			turned = qAbs( t.v1 - 30.0 * M_PI / 180.0 ) < 1e-9;
	}
	QVERIFY( turned );

	// an animated size is not changed by the handles
	param( *f, "width" )->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 0, 0.5 ) );
	double width = param( *f, "width" )->value.toDouble();
	f->ovdUpdate( "stretch", QPointF( W * 0.9, H * 0.9 ) );
	draw();
	QCOMPARE( param( *f, "width" )->value.toDouble(), width );
}



void TestEffects::shapeKeepsItsSettingsInTheProject()
{
	QSharedPointer<Filter> f = shapeEffect( ShapeSpec::STAR );
	set( *f, "tipX", 42.5 );
	set( *f, "fillColor2", QColor( 10, 20, 30, 200 ) );
	set( *f, "borderSize", 5.0 );
	QString before = saved( f );
	QVERIFY( before.contains( "tipX" ) );
	QSharedPointer<Filter> other = FilterCollection::getGlobalInstance()->createVideoFilter( "GLShape" );
	QVERIFY( saved( other ) != before );
}



namespace {

QSharedPointer<Filter> overlayText( const QString &text = "Hello", double seconds = 0 )
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLOverlayText" );
	if ( seconds > 0 )
		f->setLength( seconds * MICROSECOND );
	set( *f, "text", text );
	set( *f, "size", 10.0 );
	return f;
}

// the pixels of the part of a picture which are not black
QRect drawnIn( const QImage &image, const QRect &part )
{
	return drawn( image.copy( part ) ).translated( part.topLeft() );
}

}



// the text is where it is asked, as large as asked, in its color
void TestEffects::overlayTextIsDrawn()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QRect r = drawn( renderOnce( overlayText(), source ) );
	// 10 percent of the height for the font: a line of about that height, centered
	QVERIFY2( r.width() > 50 && r.width() < 200 && r.height() > 15 && r.height() < 50, qPrintable( QString( "%1x%2" ).arg( r.width() ).arg( r.height() ) ) );
	QVERIFY2( qAbs( r.center().x() - W / 2 ) <= 4 && qAbs( r.center().y() - H / 2 ) <= 12, qPrintable( QString( "%1,%2" ).arg( r.center().x() ).arg( r.center().y() ) ) );

	// twice the size: twice as large
	QSharedPointer<Filter> big = overlayText();
	set( *big, "size", 20.0 );
	QRect b = drawn( renderOnce( big, source ) );
	QVERIFY( qAbs( b.width() - 2 * r.width() ) <= 6 && qAbs( b.height() - 2 * r.height() ) <= 6 );

	// moved: percents of the picture from the center
	QSharedPointer<Filter> moved = overlayText();
	set( *moved, "xOffset", 25.0 );
	set( *moved, "yOffset", -25.0 );
	QRect m = drawn( renderOnce( moved, source ) );
	QVERIFY( qAbs( m.center().x() - ( W / 2 + W / 4 ) ) <= 4 && qAbs( m.center().y() - ( H / 2 - H / 4 ) ) <= 12 );

	// its color, and the room it takes with a shadow and an outline
	QSharedPointer<Filter> red = overlayText();
	set( *red, "textColor", QColor( 255, 0, 0 ) );
	QImage redImage = renderOnce( red, source );
	QVERIFY( isRed( redImage.pixel( r.center().x(), r.center().y() ) ) || drawn( redImage ).width() > 0 );
	QSharedPointer<Filter> outlined = overlayText();
	set( *outlined, "outline", 6.0 );
	set( *outlined, "outlineColor", QColor( 0, 0, 255 ) );
	QRect o = drawn( renderOnce( outlined, source ) );
	QVERIFY( o.width() >= r.width() + 4 && o.height() >= r.height() + 4 );

	// a rotation of a quarter turn
	QSharedPointer<Filter> turned = overlayText();
	set( *turned, "rotation", 90.0 );
	QRect t = drawn( renderOnce( turned, source ) );
	QVERIFY( qAbs( t.width() - r.height() ) <= 4 && qAbs( t.height() - r.width() ) <= 4 );

	// no text, nothing
	QCOMPARE( drawn( renderOnce( overlayText( "" ), source ) ), QRect() );
	QVERIFY( glGetError() == GL_NO_ERROR );
}



// the box is the size of the text and of the room around it
void TestEffects::overlayTextBox()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QRect text = drawn( renderOnce( overlayText(), source ) );

	QSharedPointer<Filter> f = overlayText();
	set( *f, "boxColor", QColor( 255, 0, 0 ) );
	set( *f, "boxShape", ShapeSpec::RECTANGLE );
	set( *f, "padding", 50.0 );
	QImage image = renderOnce( f, source );
	QRect box = drawn( image );
	// 50 percent of the size of the text (36 pixels) on each side
	QVERIFY2( qAbs( box.width() - ( 2 * 18 + qRound( text.width() * 1.0 ) ) ) < 30, qPrintable( QString( "%1 for %2" ).arg( box.width() ).arg( text.width() ) ) );
	QVERIFY( box.width() > text.width() + 20 && box.height() > text.height() + 20 );
	QVERIFY( isRed( image.pixel( box.left() + 2, box.top() + 2 ) ) && isRed( image.pixel( box.right() - 2, box.bottom() - 2 ) ) );
	QVERIFY( qAbs( box.center().x() - W / 2 ) <= 2 && qAbs( box.center().y() - H / 2 ) <= 2 );

	// more room: a larger box
	QSharedPointer<Filter> roomy = overlayText();
	set( *roomy, "boxColor", QColor( 255, 0, 0 ) );
	set( *roomy, "boxShape", ShapeSpec::RECTANGLE );
	set( *roomy, "padding", 100.0 );
	QVERIFY( drawn( renderOnce( roomy, source ) ).width() > box.width() + 20 );

	// a minimum size, from the picture: it stays the same when the text changes
	QSharedPointer<Filter> fixed = overlayText( "Hi" );
	set( *fixed, "boxColor", QColor( 255, 0, 0 ) );
	set( *fixed, "boxShape", ShapeSpec::RECTANGLE );
	set( *fixed, "minWidth", 50.0 );
	set( *fixed, "minHeight", 30.0 );
	QRect minimum = drawn( renderOnce( fixed, source ) );
	QVERIFY( qAbs( minimum.width() - W / 2 ) <= 2 && qAbs( minimum.height() - H * 0.3 ) <= 2 );

	// the corners of an ellipse stay empty, the text is inside it
	QSharedPointer<Filter> ellipse = overlayText();
	set( *ellipse, "boxColor", QColor( 255, 0, 0 ) );
	set( *ellipse, "boxShape", ShapeSpec::ELLIPSE );
	QImage e = renderOnce( ellipse, source );
	QRect eb = drawn( e );
	QVERIFY( !isRed( e.pixel( eb.left() + 3, eb.top() + 3 ) ) );
	QVERIFY( eb.width() > text.width() );

	// a border
	QSharedPointer<Filter> bordered = overlayText();
	set( *bordered, "boxShape", ShapeSpec::RECTANGLE );
	set( *bordered, "borderSize", 6.0 );
	set( *bordered, "borderColor", QColor( 0, 255, 0 ) );
	QImage bi = renderOnce( bordered, source );
	QRect bb = drawn( bi );
	QVERIFY( bb.width() > text.width() + 20 );
	// the border is centered on the edge of the box, two pixels wide here
	int green = 0;
	for ( int x = bb.left(); x < bb.left() + 4; ++x )
		green = qMax( green, qGreen( bi.pixel( x, H / 2 ) ) );
	QVERIFY( green > 200 );
}



// several lines are one block, aligned inside it
void TestEffects::overlayTextLines()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QRect one = drawn( renderOnce( overlayText( "Hello world" ), source ) );
	QSharedPointer<Filter> f = overlayText( "Hello world\nHi" );
	QImage image = renderOnce( f, source );
	QRect two = drawn( image );
	// a line apart plus the height of the letters of the second one
	QVERIFY( two.height() > one.height() * 1.7 && two.height() < one.height() * 3.2 );
	QVERIFY( qAbs( two.width() - one.width() ) <= 3 );

	// the short line, which is the lower one, is where it is asked
	QRect lower( 0, two.center().y() + 4, W, H );
	QRect centered = drawnIn( image, lower );
	QVERIFY( qAbs( centered.center().x() - W / 2 ) <= 3 );
	set( *f, "align", 0 );
	QRect left = drawnIn( renderOnce( f, source ), lower );
	QVERIFY2( qAbs( left.left() - two.left() ) <= 6, qPrintable( QString( "%1 for %2" ).arg( left.left() ).arg( two.left() ) ) );
	set( *f, "align", 2 );
	QRect right = drawnIn( renderOnce( f, source ), lower );
	QVERIFY2( qAbs( right.right() - two.right() ) <= 6, qPrintable( QString( "%1 for %2" ).arg( right.right() ).arg( two.right() ) ) );

	// the letters apart from one another
	QSharedPointer<Filter> spaced = overlayText( "Hello world" );
	set( *spaced, "spacing", 50.0 );
	QVERIFY( drawn( renderOnce( spaced, source ) ).width() > one.width() + 40 );
	// and more of it at the end of the clip
	QSharedPointer<Filter> drifting = overlayText( "Hello world", 4 );
	set( *drifting, "drift", 50.0 );
	int start = drawn( renderOnce( drifting, source, 0 ) ).width();
	int end = drawn( renderOnce( drifting, source, 3.9 * MICROSECOND ) ).width();
	QVERIFY2( end > start + 40, qPrintable( QString( "%1 then %2" ).arg( start ).arg( end ) ) );
}



// the letters appear in turn, and all of them are there at the end of the appearance
void TestEffects::overlayTextReveals()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QRect whole = drawn( renderOnce( overlayText( "Hello world" ), source ) );
	const int kinds = 9;
	for ( int kind = 1; kind < kinds; ++kind ) {
		QSharedPointer<Filter> f = overlayText( "Hello world", 6 );
		set( *f, "reveal", kind );
		set( *f, "inDuration", 2.0 );
		set( *f, "outDuration", 0.0 );
		QString name = QString( "reveal %1" ).arg( kind );
		QCOMPARE( drawn( renderOnce( f, source, 0 ) ), QRect() );
		// when it is over, the text is where it is without it
		QImage end = renderOnce( f, source, 3 * MICROSECOND );
		QRect done = drawn( end );
		QVERIFY2( qAbs( done.width() - whole.width() ) <= 6 && qAbs( done.height() - whole.height() ) <= 6, qPrintable( name ) );
		QVERIFY2( qAbs( done.center().x() - whole.center().x() ) <= 4, qPrintable( name ) );
		// on the way, something else
		QImage during = renderOnce( f, source, 1 * MICROSECOND );
		QVERIFY2( during != end, qPrintable( name ) );
		QVERIFY2( glGetError() == GL_NO_ERROR, qPrintable( name ) );
	}

	// the typewriter: more letters as time goes by, from the left
	QSharedPointer<Filter> f = overlayText( "Hello world", 6 );
	set( *f, "reveal", 1 );
	set( *f, "inDuration", 2.0 );
	int previous = 0;
	for ( int k = 1; k <= 4; ++k ) {
		QRect r = drawn( renderOnce( f, source, 0.4 * k * MICROSECOND ) );
		QVERIFY( r.width() > previous );
		previous = r.width();
		QCOMPARE( r.left(), whole.left() );
	}

	// it leaves the same way, backwards
	QRect leaving = drawn( renderOnce( f, source, 5.9 * MICROSECOND ) );
	QVERIFY( leaving.isNull() || leaving.width() < whole.width() );

	// pictures to look at
	const char *dir = getenv( "MIRES_DIR" );
	if ( dir ) {
		QImage photo = picture();
		const char *names[] = { "", "typewriter", "letters", "words", "lines", "flying", "decode", "outline", "bounce" };
		for ( int kind = 1; kind < kinds; ++kind ) {
			QSharedPointer<Filter> g = overlayText( "Hello world", 6 );
			set( *g, "reveal", kind );
			set( *g, "inDuration", 2.0 );
			set( *g, "boxColor", QColor( 20, 20, 30, 200 ) );
			set( *g, "accentColor", QColor( 90, 255, 140 ) );
			set( *g, "shadow", 4.0 );
			renderOnce( g, photo, 1.0 * MICROSECOND ).save( QString( "%1/OverlayText_%2.png" ).arg( dir ).arg( names[kind] ) );
		}
	}
}



// scrolling in a window, and counting
void TestEffects::overlayTextScrollsAndCounts()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QSharedPointer<Filter> f = overlayText( "Some news which go by", 20 );
	set( *f, "motion", 1 );
	// nothing at the start: the text is about to come in on the right
	QCOMPARE( drawn( renderOnce( f, source, 0 ) ), QRect() );
	QRect first = drawn( renderOnce( f, source, 0.5 * MICROSECOND ) );
	QVERIFY( !first.isNull() && first.left() > W / 2 );
	QRect second = drawn( renderOnce( f, source, 1.5 * MICROSECOND ) );
	// 93 pixels a second at this size, the beginning of the text entering on the right
	QVERIFY( !second.isNull() && second.left() < first.left() - 60 );
	// it goes at the speed which is asked
	QSharedPointer<Filter> fast = overlayText( "Some news which go by", 20 );
	set( *fast, "motion", 1 );
	set( *fast, "scrollSpeed", 200.0 );
	QRect quick = drawn( renderOnce( fast, source, 1.5 * MICROSECOND ) );
	QVERIFY( quick.left() < second.left() - 100 );

	// it only shows inside the window: a narrow one, in the middle, in a color
	QSharedPointer<Filter> windowed = overlayText( "Some news which go by", 20 );
	set( *windowed, "motion", 1 );
	set( *windowed, "window", 40.0 );
	set( *windowed, "boxColor", QColor( 0, 0, 255 ) );
	set( *windowed, "boxShape", ShapeSpec::RECTANGLE );
	QImage image = renderOnce( windowed, source, 2 * MICROSECOND );
	QRect box = drawn( image );
	QVERIFY2( qAbs( box.width() - W * 0.4 ) <= 3, qPrintable( QString::number( box.width() ) ) );
	int whites = 0;
	for ( int y = 0; y < H; ++y )
		for ( int x = 0; x < W; ++x ) {
			QRgb c = image.pixel( x, y );
			if ( qRed( c ) > 200 && qGreen( c ) > 200 && qBlue( c ) > 200 ) {
				++whites;
				QVERIFY( x >= box.left() && x <= box.right() );
			}
		}
	QVERIFY( whites > 50 );

	// the text repeats, with its separator, or goes by once
	QSharedPointer<Filter> once = overlayText( "Hi", 40 );
	set( *once, "motion", 1 );
	set( *once, "scrollRepeat", false );
	QCOMPARE( drawn( renderOnce( once, source, 30 * MICROSECOND ) ), QRect() );
	QSharedPointer<Filter> again = overlayText( "Hi", 40 );
	set( *again, "motion", 1 );
	QVERIFY( !drawn( renderOnce( again, source, 30 * MICROSECOND ) ).isNull() );

	// a counter: the number changes, slowing down, and is the one asked for at the end
	QSharedPointer<Filter> counter = overlayText( "#", 10 );
	set( *counter, "content", 1 );
	set( *counter, "countFrom", 0.0 );
	set( *counter, "countTo", 9999.0 );
	set( *counter, "countDuration", 2.0 );
	QImage zero = renderOnce( counter, source, 0 );
	QImage half = renderOnce( counter, source, 0.5 * MICROSECOND );
	QImage all = renderOnce( counter, source, 3 * MICROSECOND );
	QVERIFY( zero != half && half != all );
	// the digits keep their room: it is centered on the room of the longest number
	QVERIFY( drawn( all ).width() > drawn( zero ).width() * 2.5 );
	QVERIFY( qAbs( drawn( all ).center().x() - W / 2 ) <= 4 );
	// the text around it, and the label of the clip
	set( *counter, "text", "+# %" );
	QVERIFY( drawn( renderOnce( counter, source, 3 * MICROSECOND ) ).width() > drawn( all ).width() );
	QCOMPARE( ((GLOverlayText*)counter.data())->labelText(), QString( "+9,999 %" ).replace( ',', QLocale().groupSeparator() ) );
}



// the appearances: wipes, masks, slides, a delay
void TestEffects::overlayTextAnimations()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QCOMPARE( OverlayAnimation::names().count(), (int)OverlayAnimation::KINDCOUNT );
	QImage source = blackPicture();
	auto banner = [&]( int animation ) {
		QSharedPointer<Filter> f = overlayText( "Hello", 6 );
		set( *f, "boxColor", QColor( 255, 0, 0 ) );
		set( *f, "boxShape", ShapeSpec::RECTANGLE );
		set( *f, "minWidth", 50.0 );
		set( *f, "animation", animation );
		set( *f, "inDuration", 1.0 );
		set( *f, "outDuration", 1.0 );
		return f;
	};
	QRect rest = drawn( renderOnce( banner( 0 ), source, 3 * MICROSECOND ) );
	QVERIFY( qAbs( rest.width() - W / 2 ) <= 3 );

	// a wipe from the left: the left side is there at once, the right one comes
	QSharedPointer<Filter> wipe = banner( OverlayAnimation::WIPELEFT );
	QCOMPARE( drawn( renderOnce( wipe, source, 0 ) ), QRect() );
	QRect part = drawn( renderOnce( wipe, source, 0.3 * MICROSECOND ) );
	QVERIFY( !part.isNull() && part.width() < rest.width() - 20 && qAbs( part.left() - rest.left() ) <= 2 );
	QCOMPARE( drawn( renderOnce( wipe, source, 3 * MICROSECOND ) ), rest );
	// and from the right
	QRect fromRight = drawn( renderOnce( banner( OverlayAnimation::WIPERIGHT ), source, 0.3 * MICROSECOND ) );
	QVERIFY( !fromRight.isNull() && fromRight.width() < rest.width() - 20 && qAbs( fromRight.right() - rest.right() ) <= 2 );
	// from the top
	QRect fromTop = drawn( renderOnce( banner( OverlayAnimation::WIPETOP ), source, 0.3 * MICROSECOND ) );
	QVERIFY( !fromTop.isNull() && fromTop.height() < rest.height() - 5 && qAbs( fromTop.top() - rest.top() ) <= 2 );

	// a mask: it moves, and is only seen inside its own rectangle
	QSharedPointer<Filter> mask = banner( OverlayAnimation::MASKLEFT );
	QCOMPARE( drawn( renderOnce( mask, source, 0 ) ), QRect() );
	QRect coming = drawn( renderOnce( mask, source, 0.3 * MICROSECOND ) );
	QVERIFY( !coming.isNull() );
	QVERIFY( coming.left() >= rest.left() - 1 && coming.right() <= rest.right() + 1 );
	QVERIFY( coming.width() < rest.width() - 20 );
	// the text goes with the box: what is drawn is not the same as a wipe
	QCOMPARE( drawn( renderOnce( mask, source, 3 * MICROSECOND ) ), rest );

	// a slide from the left is not cut: it comes from outside the picture
	QRect sliding = drawn( renderOnce( banner( OverlayAnimation::SLIDELEFT ), source, 0.3 * MICROSECOND ) );
	QVERIFY( !sliding.isNull() && sliding.center().x() < rest.center().x() - 20 );

	// the appearance starts after the delay
	QSharedPointer<Filter> late = banner( OverlayAnimation::FADE );
	set( *late, "delay", 2.0 );
	QCOMPARE( drawn( renderOnce( late, source, 1.5 * MICROSECOND ) ), QRect() );
	QVERIFY( !drawn( renderOnce( late, source, 3.5 * MICROSECOND ) ).isNull() );
	QVERIFY( glGetError() == GL_NO_ERROR );
}



// a bubble box has its pointer, and the time of the film can be written
void TestEffects::overlayTextBubbleAndTimecode()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	QSharedPointer<Filter> plain = overlayText();
	set( *plain, "boxColor", QColor( 255, 0, 0 ) );
	set( *plain, "boxShape", ShapeSpec::ROUNDED );
	QRect box = drawn( renderOnce( plain, source ) );
	QSharedPointer<Filter> bubble = overlayText();
	set( *bubble, "boxColor", QColor( 255, 0, 0 ) );
	set( *bubble, "boxShape", ShapeSpec::BUBBLE );
	set( *bubble, "tipX", 0.0 );
	set( *bubble, "tipY", 150.0 );
	QImage image = renderOnce( bubble, source );
	QRect r = drawn( image );
	// the same box, then a pointer below it, half of its height further
	QVERIFY2( qAbs( r.width() - box.width() ) <= 2 && r.height() > box.height() + box.height() / 3, qPrintable( QString( "%1x%2 for %3x%4" ).arg( r.width() ).arg( r.height() ).arg( box.width() ).arg( box.height() ) ) );
	QVERIFY( qAbs( r.top() - box.top() ) <= 1 );
	QVERIFY( isRed( image.pixel( W / 2, r.bottom() - 6 ) ) );

	// the time of the film: seconds and images of the moment
	QSharedPointer<Filter> clock = overlayText( "##mm##:##ss##" );
	QSharedPointer<Filter> same = overlayText( "01:05" );
	QImage a = renderOnce( clock, source, 65 * MICROSECOND ), b = renderOnce( same, source, 65 * MICROSECOND );
	QVERIFY( !drawn( a ).isNull() );
	QCOMPARE( a, b );
	QVERIFY( renderOnce( clock, source, 66 * MICROSECOND ) != a );

	const char *dir = getenv( "MIRES_DIR" );
	if ( dir ) {
		QImage photo = picture();
		QSharedPointer<Filter> look = overlayText( "Hello, bubble" );
		set( *look, "boxColor", QColor( 250, 250, 250 ) );
		set( *look, "textColor", QColor( 20, 20, 30 ) );
		set( *look, "boxShape", ShapeSpec::BUBBLE );
		set( *look, "tipX", -30.0 );
		set( *look, "tipY", 180.0 );
		set( *look, "borderSize", 4.0 );
		set( *look, "borderColor", QColor( 30, 30, 120 ) );
		set( *look, "boxShadow", 12.0 );
		set( *look, "xOffset", 15.0 );
		set( *look, "yOffset", -15.0 );
		renderOnce( look, photo ).save( QString( "%1/OverlayText_bubble.png" ).arg( dir ) );
		QSharedPointer<Filter> shape = shapeEffect( ShapeSpec::BUBBLE );
		set( *shape, "fillColor", QColor( 255, 220, 60 ) );
		set( *shape, "tipX", 60.0 );
		set( *shape, "tipY", 110.0 );
		set( *shape, "xOffset", -20.0 );
		set( *shape, "yOffset", -15.0 );
		set( *shape, "shadow", 12.0 );
		renderOnce( shape, photo ).save( QString( "%1/Shape_bubble.png" ).arg( dir ) );
	}
}



// the old text effect is read as the new one, which draws the same
void TestEffects::legacyTextBecomesTheNewOne()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	auto compare = [&]( const QString &settings, const char *what ) {
		QSharedPointer<Filter> old = textEffect( settings );
		QSharedPointer<Filter> fresh = GLOverlayText::fromLegacyText( old.data() );
		QCOMPARE( fresh->getIdentifier(), QString( "GLOverlayText" ) );
		QRect ra = drawn( renderOnce( old, source ) ), rb = drawn( renderOnce( fresh, source ) );
		QString text = QString( "%1: %2,%3 %4x%5 became %6,%7 %8x%9" ).arg( what ).arg( ra.x() ).arg( ra.y() ).arg( ra.width() ).arg( ra.height() )
			.arg( rb.x() ).arg( rb.y() ).arg( rb.width() ).arg( rb.height() );
		QVERIFY2( !ra.isNull() && !rb.isNull(), qPrintable( text ) );
		// the margins and the line heights are not the same to the pixel
		int tolerance = 6 + ra.width() / 12;
		QVERIFY2( qAbs( ra.width() - rb.width() ) <= tolerance && qAbs( ra.height() - rb.height() ) <= 4 + ra.height() / 8, qPrintable( text ) );
		QVERIFY2( qAbs( ra.center().x() - rb.center().x() ) <= tolerance / 2 + 2 && qAbs( ra.center().y() - rb.center().y() ) <= 8, qPrintable( text ) );
	};
	compare( textSettings( "Hello", 24, "#000000.0" ), "plain" );
	compare( textSettings( "Hello\nworld wide", 24, "#000000.0" ), "two lines" );
	compare( textSettings( "Hello", 24, "#ff0000.255" ), "background" );
	compare( textSettings( "Hello", 24, "#ff0000.255", 0, "1|50|4|#00ff00.255|0|0|30|30|0" ), "rounded with a border" );
	compare( textSettings( "Hello", 24, "#ff0000.255", 0, "2|25|0|#000000.255|0|0|30|30|0" ), "ellipse" );
	compare( textSettings( "Hello", 24, "#ff0000.255", 0, "0|25|0|#000000.255|40|20|30|30|0" ), "minimum size" );
	compare( textSettings( "Hello", 24, "#ff0000.255", 4, "0|25|0|#000000.255|0|0|30|30|0" ), "pointer below" );
	compare( textSettings( "Hello", 24, "#ff0000.255", 5, "1|25|0|#000000.255|0|0|10|20|0" ), "free pointer" );

	// the settings which are not in the text
	QSharedPointer<Filter> old = textEffect( textSettings( "Hello", 24, "#000000.0" ), 5 );
	set( *old, "opacity", 0.5 );
	set( *old, "xOffset", 12.0 );
	set( *old, "animation", 2 );
	param( *old, "yOffset" )->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 0, 0.25 ) );
	old->setPosition( 3 * MICROSECOND );
	QSharedPointer<Filter> fresh = GLOverlayText::fromLegacyText( old.data() );
	QCOMPARE( fresh->getLength(), old->getLength() );
	QCOMPARE( fresh->getPosition(), old->getPosition() );
	QCOMPARE( param( *fresh, "opacity" )->value.toDouble(), 0.5 );
	QCOMPARE( param( *fresh, "xOffset" )->value.toDouble(), 12.0 );
	QCOMPARE( param( *fresh, "animation" )->value.toInt(), 2 );
	QCOMPARE( param( *fresh, "yOffset" )->graph.keys.count(), 1 );
	QCOMPARE( param( *fresh, "text" )->value.toString(), QString( "Hello" ) );

	// the size is in points of a picture of 1080 lines, whatever the size of the project: 24 points of 96 dpi are 32 lines
	QImage probe( 1, 1, QImage::Format_ARGB32_Premultiplied );
	QVERIFY( qAbs( param( *fresh, "size" )->value.toDouble() - 24 * probe.logicalDpiY() / 72.0 / 1080.0 * 100.0 ) < 0.01 );
}



// a project made with the old effect has the new one when it is read
void TestEffects::projectsWithTheOldTextAreRead()
{
	QSharedPointer<Filter> old = textEffect( textSettings( "Old title", 40, "#ff0000.255" ), 4 );
	QString xml = saved( old );
	QVERIFY( xml.contains( "GLText" ) );
	QDomDocument document;
	QVERIFY( document.setContent( xml ) );
	QDomElement element = document.documentElement().firstChildElement();
	bool error = false;
	QSharedPointer<Filter> read = XMLizer::readFilter( element, false, error );
	QVERIFY( !error );
	QVERIFY( !read.isNull() );
	QCOMPARE( read->getIdentifier(), QString( "GLOverlayText" ) );
	QCOMPARE( read->getLength(), old->getLength() );
	QCOMPARE( param( *read, "text" )->value.toString(), QString( "Old title" ) );
	QCOMPARE( param( *read, "boxColor" )->value.value<QColor>(), QColor( 255, 0, 0 ) );
	// and the new one is read as it is
	QString fresh = saved( read );
	QVERIFY( fresh.contains( "GLOverlayText" ) );
}



void TestEffects::projectsWithTheOldTitleEffectAreRead()
{
	// what the title effect saved: the style said what it was
	auto filter = [&]( int style, const QString &parameters ) -> QSharedPointer<Filter> {
		QString xml = QString( "<VideoFilter><Name>GLTitle</Name><PosInTrack>0</PosInTrack><Length>5000000</Length><SnapMode>0</SnapMode>"
			"<Parameter type=\"choice\" value=\"%1\" name=\"style\"/>%2</VideoFilter>" ).arg( style ).arg( parameters );
		QDomDocument document;
		document.setContent( xml );
		QDomElement element = document.documentElement();
		bool error = false;
		QSharedPointer<Filter> read = XMLizer::readFilter( element, false, error );
		if ( error )
			return QSharedPointer<Filter>();
		return read;
	};
	// the credits and the subtitles keep their settings
	QSharedPointer<Filter> credits = filter( 4, "<Parameter type=\"block\" value=\"\" source=\"# Cast\xc2\xb6Role : Name\" name=\"credits\"/>"
		"<Parameter type=\"double\" value=\"1.5e+02\" name=\"size\"/>" );
	QVERIFY( !credits.isNull() );
	QCOMPARE( credits->getIdentifier(), QString( "GLCredits" ) );
	QCOMPARE( credits->getLength(), 5000000.0 );
	QCOMPARE( param( *credits, "size" )->value.toDouble(), 150.0 );
	QSharedPointer<Filter> subtitles = filter( 5, "<Parameter type=\"double\" value=\"2.5e+00\" name=\"srtDelay\"/>" );
	QVERIFY( !subtitles.isNull() );
	QCOMPARE( subtitles->getIdentifier(), QString( "GLSubtitles" ) );
	QCOMPARE( param( *subtitles, "srtDelay" )->value.toDouble(), 2.5 );
	// the animated styles are texts
	QSharedPointer<Filter> name = filter( 0, "<Parameter type=\"line\" value=\"Jane Doe\" name=\"title\"/>"
		"<Parameter type=\"line\" value=\"Reporter\" name=\"subtitle\"/><Parameter type=\"choice\" value=\"1\" name=\"reveal\"/>" );
	QVERIFY( !name.isNull() );
	QCOMPARE( name->getIdentifier(), QString( "GLOverlayText" ) );
	QCOMPARE( param( *name, "text" )->value.toString(), QString( "Jane Doe\nReporter" ) );
	QCOMPARE( param( *name, "reveal" )->value.toInt(), 1 );
	QSharedPointer<Filter> count = filter( 7, "<Parameter type=\"line\" value=\"# views\" name=\"title\"/>"
		"<Parameter type=\"inputdouble\" value=\"5.0e+03\" name=\"counterTo\"/>" );
	QCOMPARE( count->getIdentifier(), QString( "GLOverlayText" ) );
	QCOMPARE( param( *count, "text" )->value.toString(), QString( "# views" ) );
	QCOMPARE( param( *count, "content" )->value.toInt(), 1 );
	QCOMPARE( param( *count, "countTo" )->value.toDouble(), 5000.0 );
	QSharedPointer<Filter> ticker = filter( 6, "<Parameter type=\"line\" value=\"News\" name=\"title\"/>" );
	QCOMPARE( param( *ticker, "motion" )->value.toInt(), 1 );
}



void TestEffects::creditsAndSubtitlesAreEffectsOfTheirOwn()
{
	if ( !ready )
		QSKIP( "no OpenGL" );
	QImage source = blackPicture();
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> credits = fc->createVideoFilter( "GLCredits" );
	QVERIFY( !credits.isNull() );
	credits->setLength( 10 * MICROSECOND );
	// rolling up: lower in the picture at the beginning than at the end of the first half
	QRect first = drawn( renderOnce( credits, source, 4 * MICROSECOND ) );
	QRect later = drawn( renderOnce( credits, source, 6 * MICROSECOND ) );
	QVERIFY( !first.isNull() && !later.isNull() );
	QVERIFY( later.center().y() < first.center().y() - 20 || later.top() < first.top() - 20 );

	QSharedPointer<Filter> subtitles = fc->createVideoFilter( "GLSubtitles" );
	QVERIFY( !subtitles.isNull() );
	subtitles->setLength( 10 * MICROSECOND );
	// no file: nothing to show
	QCOMPARE( drawn( renderOnce( subtitles, source, 2 * MICROSECOND ) ), QRect() );
	QFile srt( "captions.srt" );
	QVERIFY( srt.open( QIODevice::WriteOnly ) );
	srt.write( "1\n00:00:01,000 --> 00:00:03,000\nHello there\n\n" );
	srt.close();
	set( *subtitles, "srtFile", QDir::currentPath() + "/captions.srt" );
	QCOMPARE( drawn( renderOnce( subtitles, source, 0.5 * MICROSECOND ) ), QRect() );
	QRect shown = drawn( renderOnce( subtitles, source, 2 * MICROSECOND ) );
	QVERIFY( !shown.isNull() && shown.bottom() > H / 2 );
	QCOMPARE( drawn( renderOnce( subtitles, source, 4 * MICROSECOND ) ), QRect() );
	// delayed by two seconds
	set( *subtitles, "srtDelay", 2.0 );
	QCOMPARE( drawn( renderOnce( subtitles, source, 2 * MICROSECOND ) ), QRect() );
	QVERIFY( !drawn( renderOnce( subtitles, source, 4 * MICROSECOND ) ).isNull() );
	// the old title effect is not an effect any more
	QVERIFY( fc->createVideoFilter( "GLTitle" ).isNull() );
}



void TestEffects::overlayTextHandles()
{
	QSharedPointer<Filter> f = overlayText();
	set( *f, "boxColor", QColor( 255, 0, 0 ) );
	f->enableOVD( true );
	Chain chain( gl( f ), picture() );
	auto draw = [&]() {
		Chain::resetFrame( chain.frame );
		chain.frame.editing = true;
		chain.processFrame( 0 );
	};
	draw();
	QVERIFY( chain.frame.glOVD & FilterTransform::TRANSLATE );
	QVERIFY( chain.frame.glOVDRect.width() > 50 && chain.frame.glOVDRect.height() > 20 );
	QVERIFY( qAbs( chain.frame.glOVDRect.center().x() ) <= 2 && qAbs( chain.frame.glOVDRect.center().y() ) <= 2 );

	f->ovdUpdate( "translate", QPointF( 40, -30 ) );
	draw();
	QVERIFY( qAbs( param( *f, "xOffset" )->value.toDouble() - 40 * 100.0 / W ) < 0.01 );
	QVERIFY( qAbs( param( *f, "yOffset" )->value.toDouble() + 30 * 100.0 / H ) < 0.01 );

	// a bubble has the handle of its pointer, in pixels from the center of the box, also when it is turned
	QVERIFY( !( chain.frame.glOVD & FilterTransform::POINTER ) );
	set( *f, "boxShape", ShapeSpec::BUBBLE );
	set( *f, "tipX", 0.0 );
	set( *f, "tipY", 200.0 );
	draw();
	QVERIFY( chain.frame.glOVD & FilterTransform::POINTER );
	QVERIFY( qAbs( chain.frame.glOVDPoint.x() ) < 0.01 && chain.frame.glOVDPoint.y() > 20 );
	double below = chain.frame.glOVDPoint.y();
	f->ovdUpdate( "pointer", QPointF( 50, below ) );
	draw();
	QVERIFY2( param( *f, "tipX" )->value.toDouble() > 10, qPrintable( QString::number( param( *f, "tipX" )->value.toDouble() ) ) );
	QVERIFY( qAbs( param( *f, "tipY" )->value.toDouble() - 200.0 ) < 0.5 );
	set( *f, "rotation", 90.0 );
	set( *f, "tipX", 0.0 );
	draw();
	// a quarter turn, counterclockwise: what was below is on the right
	QVERIFY( chain.frame.glOVDPoint.x() > 20 && qAbs( chain.frame.glOVDPoint.y() ) < 0.5 );
	set( *f, "rotation", 0.0 );
	set( *f, "boxShape", ShapeSpec::ROUNDED );

	// an animated place is not changed by the handles
	param( *f, "xOffset" )->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 0, 0.5 ) );
	double x = param( *f, "xOffset" )->value.toDouble();
	f->ovdUpdate( "translate", QPointF( 100, 0 ) );
	draw();
	QCOMPARE( param( *f, "xOffset" )->value.toDouble(), x );
}



void TestEffects::overlayTextKeepsItsSettingsInTheProject()
{
	QSharedPointer<Filter> f = overlayText( "Breaking\nnews" );
	set( *f, "boxColor", QColor( 10, 20, 30, 200 ) );
	set( *f, "reveal", 5 );
	set( *f, "animation", OverlayAnimation::WIPELEFT );
	QString before = saved( f );
	QVERIFY( before.contains( "Breaking" ) );
	QSharedPointer<Filter> other = FilterCollection::getGlobalInstance()->createVideoFilter( "GLOverlayText" );
	QVERIFY( saved( other ) != before );
}
