#include <math.h>

#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QLineF>
#include <QPolygonF>

#include "engine/util.h"
#include "vfx/titleeffect.h"
#include "vfx/overlayanim.h"

#include "vfx/glshape.h"



ShapeSpec::ShapeSpec() :
	shape( ROUNDED ),
	radius( 25 ),
	tipX( 20 ),
	tipY( 90 ),
	tipWidth( 30 ),
	width( 70 ),
	height( 12 ),
	rotation( 0 ),
	zoom( 1 ),
	fill( SOLID ),
	fillColor( 205, 30, 40 ),
	fillColor2( 90, 10, 20 ),
	border( 0 ),
	borderColor( 255, 255, 255 ),
	shadow( 0 )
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
		case ShapeSpec::BUBBLE: {
			double rad = qMin( w, h ) * qBound( 0.0, s.radius, 50.0 ) / 100.0;
			p.addRoundedRect( r, rad, rad );
			QPointF apex( s.tipX * w / 100.0, s.tipY * h / 100.0 );
			double length = QLineF( apex, QPointF() ).length();
			if ( !p.contains( apex ) && length > 1 ) {
				// the pointer goes from the edge of the body to the point, the base of its wedge being inside the body
				QPointF dir = ( QPointF() - apex ) / length;
				double t = 0;
				while ( t < length && !p.contains( apex + dir * t ) )
					t += 0.5;
				if ( t < length ) {
					double base = qMax( 4.0, qMin( w, h ) * s.tipWidth / 100.0 );
					QPointF side( -dir.y(), dir.x() );
					// the wedge is as wide as "base" where it crosses the edge, and goes on as far as needed for its two corners to
					// be inside the body: when the pointer is almost parallel to an edge, a corner would stick out of it, and show as a step
					double depth = t + base * 0.5, half = base * 0.5 / depth;
					for ( ; depth < length; depth += 0.5 ) {
						QPointF c = apex + dir * depth;
						if ( p.contains( c + side * half * depth ) && p.contains( c - side * half * depth ) )
							break;
					}
					QPointF inside = apex + dir * depth;
					QPolygonF wedge;
					wedge << apex << inside + side * half * depth << inside - side * half * depth;
					QPainterPath wedgePath;
					wedgePath.addPolygon( wedge );
					wedgePath.closeSubpath();
					p = p.united( wedgePath );
				}
			}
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



double ShapeRenderer::textRoom( int shape )
{
	return usable( shape );
}



QRectF ShapeRenderer::body( const ShapeSpec &s, int width, int height, double sar )
{
	double w, h;
	sizes( s, width, height, sar, w, h );
	return transform( s, sar ).mapRect( QRectF( -w / 2.0, -h / 2.0, w, h ) );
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
		if ( filled ) {
			sp.setPen( Qt::NoPen );
			sp.setBrush( QColor( 0, 0, 0, 170 ) );
		}
		else {
			// a frame has the shadow of its border, and not of what it holds
			QPen line( QColor( 0, 0, 0, 170 ), s.border * u );
			line.setJoinStyle( Qt::RoundJoin );
			sp.setPen( line );
			sp.setBrush( Qt::NoBrush );
		}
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
		QStringList() << tr("Rectangle") << tr("Rounded rectangle") << tr("Ellipse") << tr("Triangle") << tr("Diamond") << tr("Arrow") << tr("Star")
			<< tr("Speech bubble"), false );
	radius = addParameter( "radius", tr("Rounded corners:"), Parameter::PDOUBLE, s.radius, 0.0, 50.0, false, "%" );
	radius->dependsOn = "shape";
	radius->shownFor << ShapeSpec::ROUNDED << ShapeSpec::BUBBLE;
	tipX = addParameter( "tipX", tr("Pointer X:"), Parameter::PINPUTDOUBLE, s.tipX, -1000.0, 1000.0, false, "%" );
	tipY = addParameter( "tipY", tr("Pointer Y:"), Parameter::PINPUTDOUBLE, s.tipY, -1000.0, 1000.0, false, "%" );
	tipWidth = addParameter( "tipWidth", tr("Pointer width:"), Parameter::PDOUBLE, s.tipWidth, 5.0, 100.0, false, "%" );
	tipX->help = tr( "Where the pointer goes, from the center of the bubble, in percents of its width." );
	tipY->help = tr( "Where the pointer goes, from the center of the bubble, in percents of its height." );
	foreach ( Parameter *p, QList<Parameter*>() << tipX << tipY << tipWidth ) {
		p->dependsOn = "shape";
		p->shownFor << ShapeSpec::BUBBLE;
	}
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

	animation = addParameter( "animation", tr("Animation:"), Parameter::PCHOICE, 0, 0, OverlayAnimation::names(), false );
	inDuration = addParameter( "inDuration", tr("Appearance:"), Parameter::PDOUBLE, 0.4, 0.0, 5.0, false, " s" );
	outDuration = addParameter( "outDuration", tr("Disappearance:"), Parameter::PDOUBLE, 0.4, 0.0, 5.0, false, " s" );
	delay = addParameter( "delay", tr("Delay:"), Parameter::PDOUBLE, 0.0, 0.0, 30.0, false, " s" );
	delay->help = tr( "The appearance starts this long after the beginning of the clip." );
}



void GLShape::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" )
		ovdOffset = val;
	else if ( type == "stretch" )
		ovdStretch = val;
	else if ( type == "pointer" )
		ovdTip = val;
}



GLShape::Picture GLShape::prepare( double pts, int W, int H, double sar )
{
	Picture pic;
	double xof = pic.xof = W * getParamValue( xOffset, pts ).toDouble() / 100.0;
	double yof = pic.yof = H * getParamValue( yOffset, pts ).toDouble() / 100.0;

	// the animation of the appearance and of the disappearance, over the length of the clip
	int kind = pic.kind = getParamValue( animation ).toInt();
	double length = getLength() / MICROSECOND;
	double time = (pts - getPosition() - getPositionOffset()) / MICROSECOND;
	OverlayAnimation::State &st = pic.st;
	st = OverlayAnimation::at( kind, time, length, getParamValue( inDuration ).toDouble(),
		getParamValue( outDuration ).toDouble(), getParamValue( delay ).toDouble() );

	ShapeSpec &s = pic.spec;
	s.shape = getParamValue( shape ).toInt();
	s.radius = getParamValue( radius ).toDouble();
	s.tipX = getParamValue( tipX ).toDouble();
	s.tipY = getParamValue( tipY ).toDouble();
	s.tipWidth = getParamValue( tipWidth ).toDouble();
	s.width = getParamValue( width, pts ).toDouble();
	s.height = getParamValue( height, pts ).toDouble();
	s.rotation = getParamValue( rotation, pts ).toDouble();
	s.zoom = qRound( st.zoom * 1000.0 ) / 1000.0;
	s.fill = getParamValue( fillMode ).toInt();
	s.fillColor = getParamValue( fillColor ).value<QColor>();
	s.fillColor2 = getParamValue( fillColor2 ).value<QColor>();
	s.border = getParamValue( borderSize ).toDouble();
	s.borderColor = getParamValue( borderColor ).value<QColor>();
	s.shadow = getParamValue( shadow ).toDouble();

	QString key = QString( "%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12|%13|%14|%15|%16|%17|%18|%19" )
		.arg( s.shape ).arg( s.radius ).arg( s.width, 0, 'g', 10 ).arg( s.height, 0, 'g', 10 ).arg( s.rotation, 0, 'g', 10 ).arg( s.zoom )
		.arg( s.fill ).arg( s.fillColor.rgba() ).arg( s.fillColor2.rgba() ).arg( s.border ).arg( s.borderColor.rgba() ).arg( s.shadow )
		.arg( s.tipX ).arg( s.tipY ).arg( s.tipWidth ).arg( W ).arg( H ).arg( sar ).arg( 0 );
	if ( key != fullKey ) {
		full = ShapeRenderer::render( s, W, H, sar );
		// where the picture goes: the room of the shape, as far as it is drawn
		fullArea = ShapeRenderer::bounds( s, W, H, sar ).intersected( QRect( -3 * W, -3 * H, 7 * W, 7 * H ) );
		fullBody = ShapeRenderer::body( s, W, H, sar ).toAlignedRect().translated( -fullArea.topLeft() );
		fullKey = key;
	}

	QString shownKey = fullKey;
	if ( OverlayAnimation::isMask( kind ) || OverlayAnimation::isWipe( kind ) )
		shownKey += QString( "|%1|%2|%3" ).arg( kind ).arg( qRound( st.away * 1000 ) ).arg( qRound( st.reveal * 1000 ) );
	pic.key = shownKey;

	// the picture is placed from the center of the shape
	QRect area = fullArea;
	QPointF center( W / 2.0 + xof, H / 2.0 + yof );
	if ( OverlayAnimation::isSlide( kind ) && st.away > 0 ) {
		switch ( kind ) {
			case OverlayAnimation::SLIDELEFT: center.rx() -= ( center.x() + area.width() / 2.0 ) * st.away; break;
			case OverlayAnimation::SLIDERIGHT: center.rx() += ( W - center.x() + area.width() / 2.0 ) * st.away; break;
			case OverlayAnimation::SLIDETOP: center.ry() -= ( center.y() + area.height() / 2.0 ) * st.away; break;
			default: center.ry() += ( H - center.y() + area.height() / 2.0 ) * st.away; break;
		}
	}
	pic.where = center + area.topLeft();
	pic.opacity = st.shown;
	return pic;
}


QImage GLShape::pictureOf( const Picture &pic )
{
	return OverlayAnimation::cut( full, fullBody, pic.kind, pic.st );
}



bool GLShape::paintPreview( QPainter &painter, double pts, int width, int height, QRect &drawn )
{
	Picture pic = prepare( pts, width, height, 1.0 );
	QImage image = pictureOf( pic );
	painter.setOpacity( getParamValue( opacity, pts ).toDouble() * pic.opacity );
	painter.drawImage( pic.where, image );
	painter.setOpacity( 1.0 );
	drawn = QRectF( pic.where, QSizeF( image.size() ) ).toAlignedRect();
	return true;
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
	// the pointer of a bubble, where it was dragged: in the space of the rectangle, from its center
	if ( !ovdTip.isNull() ) {
		QPointF pos = ovdTip.toPointF();
		double bodyW = qMax( 1.0, W * getParamValue( width, pts ).toDouble() / 100.0 );
		double bodyH = qMax( 1.0, H * getParamValue( height, pts ).toDouble() / 100.0 );
		tipX->value = qBound( -1000.0, pos.x() * 100.0 / bodyW, 1000.0 );
		tipY->value = qBound( -1000.0, pos.y() * 100.0 / bodyH, 1000.0 );
		ovdTip = QVariant();
	}
	if ( !ovdOffset.isNull() ) {
		QPointF pos = ovdOffset.toPointF();
		if ( !xOffset->graph.keys.count() )
			xOffset->value = pos.x() * 100.0 / W;
		if ( !yOffset->graph.keys.count() )
			yOffset->value = pos.y() * 100.0 / H;
		ovdOffset = QVariant();
	}

	Picture pic = prepare( pts, src->glWidth, src->glHeight, sar );
	const ShapeSpec &s = pic.spec;
	double xof = pic.xof, yof = pic.yof;

	TitleEffect *e = (TitleEffect*)el[0];
	if ( pic.key != e->key ) {
		e->setImage( pictureOf( pic ), QPoint() );
		e->key = pic.key;
	}
	e->moveImage( pic.where );

	if ( ovdEnabled() ) {
		// the corners and the sides change the width and the height, whatever the turn
		double w = qMax( 1.0, W * getParamValue( width, pts ).toDouble() / 100.0 );
		double h = qMax( 1.0, H * getParamValue( height, pts ).toDouble() / 100.0 );
		src->glOVD = FilterTransform::SCALE | FilterTransform::STRETCH;
		src->glOVDRect = QRectF( -w / 2.0, -h / 2.0, w, h );
		if ( s.shape == ShapeSpec::BUBBLE ) {
			src->glOVD |= FilterTransform::POINTER;
			src->glOVDPoint = QPointF( s.tipX * w / 100.0, s.tipY * h / 100.0 );
		}
		src->glOVDTransformList.append( FilterTransform( FilterTransform::SCALE, 1.0, 1.0 ) );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::ROTATE, s.rotation * M_PI / 180.0 ) );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, xof, yof ) );
	}

	return e->set_float( "opacity", getParamValue( opacity, pts ).toDouble() * pic.opacity );
}



QList<Effect*> GLShape::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new TitleEffect() );
	return list;
}
