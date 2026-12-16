#include <math.h>

#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPolygonF>

#include "engine/util.h"
#include "vfx/gltitle.h"

#include "vfx/glshape.h"



ShapeSpec::ShapeSpec() :
	shape( ROUNDED ),
	radius( 25 ),
	width( 70 ),
	height( 12 ),
	rotation( 0 ),
	zoom( 1 ),
	fill( SOLID ),
	fillColor( 205, 30, 40 ),
	fillColor2( 90, 10, 20 ),
	border( 0 ),
	borderColor( 255, 255, 255 ),
	shadow( 0 ),
	family( "Arial" ),
	bold( true ),
	textColor( 255, 255, 255 ),
	textSize( 55 ),
	align( CENTER ),
	scrolled( -1 ),
	repeat( true )
{
}



namespace {

// the room a shape takes next to its path: the half of the border, the shadow, and a margin for the smoothing
double padding( const ShapeSpec &s, double u )
{
	return s.border * u / 2.0 + 3 + ( s.shadow > 0 ? s.shadow * u * 0.4 + 10 * u : 0 );
}

// the part of the width of a shape the text may use
double usable( int shape )
{
	switch ( shape ) {
		case ShapeSpec::ELLIPSE:
		case ShapeSpec::DIAMOND:
			return 0.7;
		case ShapeSpec::TRIANGLE:
			return 0.5;
		case ShapeSpec::STAR:
			return 0.45;
		default:
			return 0.92;
	}
}

QFont textFont( const ShapeSpec &s, double h )
{
	QFont font( s.family );
	font.setPixelSize( qMax( 4, qRound( h * s.textSize / 100.0 ) ) );
	font.setBold( s.bold );
	font.setStyleHint( QFont::Helvetica, QFont::PreferAntialias );
	return font;
}

}



QPainterPath ShapeRenderer::path( const ShapeSpec &s, double w, double h )
{
	QPainterPath p;
	QRectF r( -w / 2.0, -h / 2.0, w, h );
	switch ( s.shape ) {
		case ShapeSpec::ROUNDED: {
			double rad = qMin( w, h ) * qBound( 0.0, s.radius, 50.0 ) / 100.0;
			p.addRoundedRect( r, rad, rad );
			break;
		}
		case ShapeSpec::ELLIPSE:
			p.addEllipse( r );
			break;
		case ShapeSpec::TRIANGLE: {
			QPolygonF t;
			t << QPointF( 0, -h / 2.0 ) << QPointF( w / 2.0, h / 2.0 ) << QPointF( -w / 2.0, h / 2.0 );
			p.addPolygon( t );
			p.closeSubpath();
			break;
		}
		case ShapeSpec::DIAMOND: {
			QPolygonF d;
			d << QPointF( 0, -h / 2.0 ) << QPointF( w / 2.0, 0 ) << QPointF( 0, h / 2.0 ) << QPointF( -w / 2.0, 0 );
			p.addPolygon( d );
			p.closeSubpath();
			break;
		}
		case ShapeSpec::ARROW: {
			double neck = w * 0.05;
			QPolygonF a;
			a << QPointF( -w / 2.0, -h / 4.0 ) << QPointF( neck, -h / 4.0 ) << QPointF( neck, -h / 2.0 ) << QPointF( w / 2.0, 0 )
				<< QPointF( neck, h / 2.0 ) << QPointF( neck, h / 4.0 ) << QPointF( -w / 2.0, h / 4.0 );
			p.addPolygon( a );
			p.closeSubpath();
			break;
		}
		case ShapeSpec::STAR: {
			// five points, the star filling its rectangle
			const double inner = 0.4;
			QPolygonF star;
			for ( int i = 0; i < 10; ++i ) {
				double angle = -M_PI / 2.0 + i * M_PI / 5.0;
				double radius = i % 2 ? inner : 1.0;
				star << QPointF( cos( angle ) * radius, sin( angle ) * radius );
			}
			// from -1 to cos(36 degrees) in height, and the width of the side points
			double top = -1.0, bottom = cos( M_PI / 5.0 ), side = sin( 2.0 * M_PI / 5.0 );
			for ( int i = 0; i < star.count(); ++i ) {
				star[i].setX( star[i].x() / side * w / 2.0 );
				star[i].setY( ( star[i].y() - top ) / ( bottom - top ) * h - h / 2.0 );
			}
			p.addPolygon( star );
			p.closeSubpath();
			break;
		}
		default:
			p.addRect( r );
	}
	return p;
}



// the size of the shape in display units, which is what the pixel aspect makes square
void ShapeRenderer::sizes( const ShapeSpec &s, int width, int height, double sar, double &w, double &h )
{
	w = qMax( 1.0, width * sar * s.width / 100.0 * s.zoom );
	h = qMax( 1.0, height * s.height / 100.0 * s.zoom );
}



// the shape turned, then back to the pixels of the picture
QTransform ShapeRenderer::transform( const ShapeSpec &s, double sar )
{
	QTransform t;
	t.scale( 1.0 / sar, 1.0 );
	t.rotate( -s.rotation );
	return t;
}



QRect ShapeRenderer::bounds( const ShapeSpec &s, int width, int height, double sar )
{
	double w, h;
	sizes( s, width, height, sar, w, h );
	double u = height / 1080.0;
	QRectF r = transform( s, sar ).map( path( s, w, h ) ).boundingRect();
	double pad = padding( s, u );
	return r.adjusted( -pad, -pad, pad, pad ).toAlignedRect();
}



QImage ShapeRenderer::render( const ShapeSpec &s, int width, int height, double sar )
{
	QRect area = bounds( s, width, height, sar );
	// a shape a lot larger than the picture would take memory for nothing
	area = area.intersected( QRect( -3 * width, -3 * height, 7 * width, 7 * height ) );
	if ( area.isEmpty() )
		return QImage();
	double u = height / 1080.0;
	double w, h;
	sizes( s, width, height, sar, w, h );
	QPainterPath body = path( s, w, h );

	QImage image( area.size(), QImage::Format_ARGB32_Premultiplied );
	image.fill( Qt::transparent );
	QTransform shapeToImage = transform( s, sar ) * QTransform::fromTranslate( -area.x(), -area.y() );
	QPainter painter( &image );
	painter.setRenderHints( QPainter::Antialiasing | QPainter::TextAntialiasing );
	painter.setTransform( shapeToImage );

	QColor first = s.fillColor, second = s.fillColor2;
	bool filled = first.alpha() > 0 || ( s.fill != ShapeSpec::SOLID && second.alpha() > 0 );
	bool outlined = s.border > 0 && s.borderColor.alpha() > 0;

	// a soft shadow: drawn small and enlarged
	if ( s.shadow > 0 && ( filled || outlined ) ) {
		const int shrink = 4;
		QImage small( qMax( 1, image.width() / shrink ), qMax( 1, image.height() / shrink ), QImage::Format_ARGB32_Premultiplied );
		small.fill( Qt::transparent );
		QPainter sp( &small );
		sp.setRenderHints( QPainter::Antialiasing );
		double offset = s.shadow * u * 0.4;
		sp.setTransform( shapeToImage * QTransform::fromTranslate( offset, offset ) * QTransform::fromScale( 1.0 / shrink, 1.0 / shrink ) );
		sp.setPen( Qt::NoPen );
		sp.setBrush( QColor( 0, 0, 0, 170 ) );
		sp.drawPath( body );
		sp.end();
		painter.save();
		painter.resetTransform();
		painter.setRenderHint( QPainter::SmoothPixmapTransform );
		painter.drawImage( QRectF( 0, 0, image.width(), image.height() ), small );
		painter.restore();
	}

	if ( filled ) {
		QRectF box = body.boundingRect();
		QBrush brush( first );
		if ( s.fill == ShapeSpec::VERTICAL ) {
			QLinearGradient gradient( 0, box.top(), 0, box.bottom() );
			gradient.setColorAt( 0, first );
			gradient.setColorAt( 1, second );
			brush = QBrush( gradient );
		}
		else if ( s.fill == ShapeSpec::HORIZONTAL ) {
			QLinearGradient gradient( box.left(), 0, box.right(), 0 );
			gradient.setColorAt( 0, first );
			gradient.setColorAt( 1, second );
			brush = QBrush( gradient );
		}
		painter.fillPath( body, brush );
	}

	if ( !s.text.isEmpty() && s.textColor.alpha() > 0 ) {
		painter.save();
		painter.setClipPath( body, Qt::IntersectClip );
		QFont font = textFont( s, h );
		QFontMetricsF metrics( font );
		double textW = metrics.horizontalAdvance( s.text );
		double room = w * usable( s.shape ) - h * 0.2;
		double centerY = s.shape == ShapeSpec::TRIANGLE ? h * 0.15 : 0.0;
		double baseline = centerY - metrics.height() / 2.0 + metrics.ascent();
		painter.setPen( s.textColor );
		painter.setBrush( Qt::NoBrush );
		if ( s.scrolled < 0 ) {
			// it stays: smaller if it does not fit
			if ( textW > room && room > 4 ) {
				font.setPixelSize( qMax( 4, qRound( font.pixelSize() * room / textW ) ) );
				metrics = QFontMetricsF( font );
				textW = metrics.horizontalAdvance( s.text );
				baseline = centerY - metrics.height() / 2.0 + metrics.ascent();
			}
			double x = -textW / 2.0;
			if ( s.align == ShapeSpec::LEFT )
				x = -room / 2.0;
			else if ( s.align == ShapeSpec::RIGHT )
				x = room / 2.0 - textW;
			painter.setFont( font );
			painter.drawText( QPointF( x, baseline ), s.text );
		}
		else {
			// it comes in from the right and goes out on the left
			painter.setFont( font );
			double item = textW + h * 0.8;
			if ( s.repeat ) {
				// the copies follow each other, the first one coming in at the start
				int last = (int)floor( s.scrolled / item );
				int first = qMax( 0, (int)floor( ( s.scrolled - w - textW ) / item ) );
				for ( int k = first; k <= last; ++k )
					painter.drawText( QPointF( w / 2.0 + k * item - s.scrolled, baseline ), s.text );
			}
			else
				painter.drawText( QPointF( w / 2.0 - s.scrolled, baseline ), s.text );
		}
		painter.restore();
	}

	if ( outlined ) {
		QPen pen( s.borderColor, s.border * u );
		pen.setJoinStyle( Qt::RoundJoin );
		painter.setPen( pen );
		painter.setBrush( Qt::NoBrush );
		painter.drawPath( body );
	}
	painter.end();
	return image;
}



GLShape::GLShape( QString id, QString name ) : GLFilter( id, name )
{
	ShapeSpec s;
	shape = addParameter( "shape", tr("Shape:"), Parameter::PCHOICE, s.shape, 0,
		QStringList() << tr("Rectangle") << tr("Rounded rectangle") << tr("Ellipse") << tr("Triangle") << tr("Diamond") << tr("Arrow") << tr("Star"), false );
	radius = addParameter( "radius", tr("Rounded corners:"), Parameter::PDOUBLE, s.radius, 0.0, 50.0, false, "%" );
	radius->dependsOn = "shape";
	radius->shownFor << ShapeSpec::ROUNDED;
	width = addParameter( "width", tr("Width:"), Parameter::PINPUTDOUBLE, s.width, 0.1, 400.0, true, "%" );
	height = addParameter( "height", tr("Height:"), Parameter::PINPUTDOUBLE, s.height, 0.1, 400.0, true, "%" );
	xOffset = addParameter( "xOffset", tr("X offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	yOffset = addParameter( "yOffset", tr("Y offset:"), Parameter::PINPUTDOUBLE, 34.0, -110.0, 110.0, true, "%" );
	rotation = addParameter( "rotation", tr("Rotation angle:"), Parameter::PDOUBLE, 0.0, -360.0, 360.0, true );
	fillMode = addParameter( "fillMode", tr("Fill:"), Parameter::PCHOICE, s.fill, 0,
		QStringList() << tr("Solid") << tr("Vertical gradient") << tr("Horizontal gradient"), false );
	fillColor = addParameter( "fillColor", tr("Fill color:"), Parameter::PRGBACOLOR, s.fillColor, "", "", false );
	fillColor2 = addParameter( "fillColor2", tr("Second color:"), Parameter::PRGBACOLOR, s.fillColor2, "", "", false );
	fillColor2->dependsOn = "fillMode";
	fillColor2->shownFor << ShapeSpec::VERTICAL << ShapeSpec::HORIZONTAL;
	borderSize = addParameter( "borderSize", tr("Border:"), Parameter::PDOUBLE, s.border, 0.0, 60.0, false );
	borderColor = addParameter( "borderColor", tr("Border color:"), Parameter::PRGBACOLOR, s.borderColor, "", "", false );
	shadow = addParameter( "shadow", tr("Shadow:"), Parameter::PDOUBLE, s.shadow, 0.0, 50.0, false );
	opacity = addParameter( "opacity", tr("Opacity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );

	text = addParameter( "text", tr("Text:"), Parameter::PLINETEXT, "", "", "", false );
	font = addParameter( "font", tr("Font:"), Parameter::PFONT, s.family, "", "", false );
	bold = addBooleanParameter( "bold", tr("Bold"), s.bold );
	textColor = addParameter( "textColor", tr("Text color:"), Parameter::PRGBACOLOR, s.textColor, "", "", false );
	textSize = addParameter( "textSize", tr("Text size:"), Parameter::PDOUBLE, s.textSize, 10.0, 100.0, false, "%" );
	textSize->help = tr( "Of the height of the shape. A text which stays is made smaller when it does not fit." );
	scroll = addParameter( "scroll", tr("Text movement:"), Parameter::PCHOICE, 0, 0,
		QStringList() << tr("Fixed") << tr("Scrolling"), false );
	align = addParameter( "align", tr("Alignment:"), Parameter::PCHOICE, s.align, 0,
		QStringList() << tr("Left") << tr("Center") << tr("Right"), false );
	align->dependsOn = "scroll";
	align->shownFor << 0;
	scrollSpeed = addParameter( "scrollSpeed", tr("Scrolling speed:"), Parameter::PDOUBLE, 100.0, 10.0, 400.0, false, "%" );
	scrollRepeat = addBooleanParameter( "scrollRepeat", tr("Repeat the text"), s.repeat );
	scrollSpeed->dependsOn = scrollRepeat->dependsOn = "scroll";
	scrollSpeed->shownFor << 1;
	scrollRepeat->shownFor << 1;

	animation = addParameter( "animation", tr("Animation:"), Parameter::PCHOICE, 0, 0,
		QStringList() << tr("None") << tr("Fade") << tr("Pop") << tr("Slide from the left") << tr("Slide from the right")
			<< tr("Slide from the top") << tr("Slide from the bottom"), false );
	inDuration = addParameter( "inDuration", tr("Appearance:"), Parameter::PDOUBLE, 0.4, 0.0, 5.0, false, " s" );
	outDuration = addParameter( "outDuration", tr("Disappearance:"), Parameter::PDOUBLE, 0.4, 0.0, 5.0, false, " s" );
}



void GLShape::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" )
		ovdOffset = val;
	else if ( type == "stretch" )
		ovdStretch = val;
}



bool GLShape::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( p );
	double W = src->glWidth, H = src->glHeight, sar = src->glSAR;
	// the animation editor converts the moves on the video (pixels) to percents of this size
	ovdReference = QSizeF( W, H );

	// what was done on the picture: the size, then the center (the center of a side or of a corner follows the size)
	if ( !ovdStretch.isNull() ) {
		QPointF size = ovdStretch.toPointF();
		if ( !width->graph.keys.count() )
			width->value = qBound( 0.1, size.x() * 100.0 / W, 400.0 );
		if ( !height->graph.keys.count() )
			height->value = qBound( 0.1, size.y() * 100.0 / H, 400.0 );
		ovdStretch = QVariant();
	}
	if ( !ovdOffset.isNull() ) {
		QPointF pos = ovdOffset.toPointF();
		if ( !xOffset->graph.keys.count() )
			xOffset->value = pos.x() * 100.0 / W;
		if ( !yOffset->graph.keys.count() )
			yOffset->value = pos.y() * 100.0 / H;
		ovdOffset = QVariant();
	}

	double xof = W * getParamValue( xOffset, pts ).toDouble() / 100.0;
	double yof = H * getParamValue( yOffset, pts ).toDouble() / 100.0;

	// the animation of the appearance and of the disappearance, over the length of the clip
	double shown = 1.0, zoom = 1.0, slide = 0.0;
	int kind = getParamValue( animation ).toInt();
	double length = getLength() / MICROSECOND;
	double time = (pts - getPosition() - getPositionOffset()) / MICROSECOND;
	if ( kind > 0 && length > 0 ) {
		double in = getParamValue( inDuration ).toDouble(), out = getParamValue( outDuration ).toDouble();
		double v = 1.0;
		if ( in > 0 )
			v = qMin( v, time / in );
		if ( out > 0 )
			v = qMin( v, (length - time) / out );
		v = v > 1.0 - 1e-4 ? 1.0 : qBound( 0.0, v, 1.0 );
		if ( kind == 1 )
			shown = v;
		else if ( kind == 2 ) {
			// ease out with a rebound
			const double c1 = 1.70158, c3 = c1 + 1.0, u = v - 1.0;
			zoom = qMax( 0.0, 1.0 + c3 * u * u * u + c1 * u * u );
			shown = qMin( 1.0, v * 4.0 );
		}
		else {
			double e = 1.0 - pow( 1.0 - v, 3.0 );
			slide = 1.0 - e;
		}
	}

	ShapeSpec s;
	s.shape = getParamValue( shape ).toInt();
	s.radius = getParamValue( radius ).toDouble();
	s.width = getParamValue( width, pts ).toDouble();
	s.height = getParamValue( height, pts ).toDouble();
	s.rotation = getParamValue( rotation, pts ).toDouble();
	s.zoom = qRound( zoom * 1000.0 ) / 1000.0;
	s.fill = getParamValue( fillMode ).toInt();
	s.fillColor = getParamValue( fillColor ).value<QColor>();
	s.fillColor2 = getParamValue( fillColor2 ).value<QColor>();
	s.border = getParamValue( borderSize ).toDouble();
	s.borderColor = getParamValue( borderColor ).value<QColor>();
	s.shadow = getParamValue( shadow ).toDouble();
	s.text = getParamValue( text ).toString();
	s.family = getParamValue( font ).toString();
	s.bold = getParamValue( bold ).toBool();
	s.textColor = getParamValue( textColor ).value<QColor>();
	s.textSize = getParamValue( textSize ).toDouble();
	s.align = getParamValue( align ).toInt();
	s.repeat = getParamValue( scrollRepeat ).toBool();
	if ( getParamValue( scroll ).toInt() == 1 && !s.text.isEmpty() ) {
		// pixels of the picture at the speed of the ticker of the titles, from the start of the clip
		double speed = 280.0 * (H / 1080.0) * getParamValue( scrollSpeed ).toDouble() / 100.0;
		s.scrolled = qRound( qMax( 0.0, time ) * speed );
	}

	TitleEffect *e = (TitleEffect*)el[0];
	QString key = QString( "%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12|%13|%14|%15|%16|%17|%18|%19|%20|%21|%22|%23" )
		.arg( s.shape ).arg( s.radius ).arg( s.width, 0, 'g', 10 ).arg( s.height, 0, 'g', 10 ).arg( s.rotation, 0, 'g', 10 ).arg( s.zoom )
		.arg( s.fill ).arg( s.fillColor.rgba() ).arg( s.fillColor2.rgba() ).arg( s.border ).arg( s.borderColor.rgba() ).arg( s.shadow )
		.arg( s.text ).arg( s.family ).arg( (int)s.bold ).arg( s.textColor.rgba() ).arg( s.textSize ).arg( s.align )
		.arg( s.scrolled ).arg( (int)s.repeat ).arg( src->glWidth ).arg( src->glHeight ).arg( sar );
	if ( key != e->key ) {
		QImage image = ShapeRenderer::render( s, src->glWidth, src->glHeight, sar );
		e->setImage( image, QPoint() );
		e->key = key;
	}

	// the picture is placed from the center of the shape
	QRect area = ShapeRenderer::bounds( s, src->glWidth, src->glHeight, sar );
	QPointF center( W / 2.0 + xof, H / 2.0 + yof );
	if ( slide > 0 ) {
		switch ( kind ) {
			case 3: center.rx() -= ( center.x() + area.width() / 2.0 ) * slide; break;
			case 4: center.rx() += ( W - center.x() + area.width() / 2.0 ) * slide; break;
			case 5: center.ry() -= ( center.y() + area.height() / 2.0 ) * slide; break;
			case 6: center.ry() += ( H - center.y() + area.height() / 2.0 ) * slide; break;
		}
	}
	e->moveImage( center + area.topLeft() );

	if ( ovdEnabled() ) {
		// the corners and the sides change the width and the height, whatever the turn
		double w = qMax( 1.0, W * getParamValue( width, pts ).toDouble() / 100.0 );
		double h = qMax( 1.0, H * getParamValue( height, pts ).toDouble() / 100.0 );
		src->glOVD = FilterTransform::SCALE | FilterTransform::STRETCH;
		src->glOVDRect = QRectF( -w / 2.0, -h / 2.0, w, h );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::SCALE, 1.0, 1.0 ) );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::ROTATE, s.rotation * M_PI / 180.0 ) );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, xof, yof ) );
	}

	return e->set_float( "opacity", getParamValue( opacity, pts ).toDouble() * shown );
}



QList<Effect*> GLShape::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new TitleEffect() );
	return list;
}
