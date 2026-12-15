#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QtMath>

#include "engine/util.h"

#include "gltext.h"



GLText::GLText( QString id, QString name ) : GLFilter( id, name )
{
	addParameters( "Arial,12,-1,5,50,0,0,0,0,0|100|0|0|#ffffff.255|#000000.0|1|0|#000000.255|0|50|50\nText" );
}



GLText::GLText( QString id, QString name, QString defaultText ) : GLFilter( id, name )
{
	addParameters( defaultText );
}



void GLText::addParameters( const QString &defaultText )
{
	editor = addParameter( "editor", tr("Editor:"), Parameter::PSTRING, defaultText, "", "", false );
	opacity = addParameter( "opacity", tr("Opacity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	xOffset = addParameter( "xOffset", tr("X offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	yOffset = addParameter( "yOffset", tr("Y offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	animation = addParameter( "animation", tr("Animation:"), Parameter::PCHOICE, 0, 0,
		QStringList() << tr("None") << tr("Fade") << tr("Pop"), false );
	inDuration = addParameter( "inDuration", tr("Appearance:"), Parameter::PDOUBLE, 0.4, 0.0, 5.0, false, " s" );
	outDuration = addParameter( "outDuration", tr("Disappearance:"), Parameter::PDOUBLE, 0.4, 0.0, 5.0, false, " s" );
}



void GLText::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" ) {
		ovdOffset = val;
	}
}



bool GLText::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	ovdReference = QSizeF( src->glWidth, src->glHeight );

	if (!ovdOffset.isNull()) {
		QPointF pos = ovdOffset.toPointF();
		if ( !xOffset->graph.keys.count() )
			xOffset->value = pos.x() * 100.0 / src->glWidth;
		if ( !yOffset->graph.keys.count() )
			yOffset->value = pos.y() * 100.0 / src->glHeight;
		
		ovdOffset = QVariant();
	}
	
	double xof = src->glWidth * getParamValue( xOffset, pts ).toDouble() / 100.0;
	double yof = src->glHeight * getParamValue( yOffset, pts ).toDouble() / 100.0;

	// the animation of the appearance and of the disappearance, over the length of the clip
	double shown = 1.0, zoom = 1.0;
	int kind = getParamValue( animation ).toInt();
	double length = getLength() / MICROSECOND;
	if ( kind > 0 && length > 0 ) {
		double time = (pts - getPosition() - getPositionOffset()) / MICROSECOND;
		double in = getParamValue( inDuration ).toDouble(), out = getParamValue( outDuration ).toDouble();
		double v = 1.0;
		if ( in > 0 )
			v = qMin( v, time / in );
		if ( out > 0 )
			v = qMin( v, (length - time) / out );
		v = v > 1.0 - 1e-4 ? 1.0 : qBound( 0.0, v, 1.0 );
		if ( kind == 1 )
			shown = v;
		else {
			// ease out with a rebound
			const double c1 = 1.70158, c3 = c1 + 1.0, u = v - 1.0;
			zoom = qMax( 0.0, 1.0 + c3 * u * u * u + c1 * u * u );
			shown = qMin( 1.0, v * 4.0 );
		}
	}

	MyTextEffect *e = (MyTextEffect*)el[0];
	bool ok = e->set_float( "left", xof )
		&& e->set_float( "top", yof )
		&& e->set_float( "zoom", zoom )
		&& e->set_float( "opacity", getParamValue( opacity, pts ).toDouble() * shown );
		
	QString text = getParamValue( editor ).toString();
	if (text.contains("##")) {
		double secs = pts / MICROSECOND;
		int hour = secs / 3600;
		int min =(secs - (hour * 3600)) / 60;
		int sec = secs - (hour * 3600) - (min * 60);
		int img = qRound((secs - (hour * 3600) - (min * 60) - sec) * p->getVideoFrameRate());
		text.replace("##h##", QString("%1").arg(hour));
		text.replace("##hh##", QString("%1").arg(hour,2,10,QChar('0')));
		text.replace("##m##", QString("%1").arg(min));
		text.replace("##mm##", QString("%1").arg(min,2,10,QChar('0')));
		text.replace("##s##", QString("%1").arg(sec));
		text.replace("##ss##", QString("%1").arg(sec,2,10,QChar('0')));
		text.replace("##i##", QString("%1").arg(img));
		text.replace("##ii##", QString("%1").arg(img,2,10,QChar('0')));
	}
	e->setText(text, src->glWidth, src->glHeight);
		
	if ( ovdEnabled() ) {
		src->glOVD = FilterTransform::TRANSLATE;
		double w = e->getImageWidth(), h = e->getImageHeight();
		src->glOVDRect = QRectF( -w / 2.0, -h / 2.0, w, h );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, xof, yof ) );
	}
	
	return ok;
}



QList<Effect*> GLText::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MyTextEffect() );
	return list;
}


#define MAXW 1920.0
#define MAXH 1080.0

QImage* MyTextEffect::drawImage( Layer layer )
{
	QFont myFont;
	myFont.setStyleHint(QFont::Helvetica, QFont::PreferAntialias);
	QPen myPen;
	myPen.setJoinStyle( Qt::RoundJoin );
	QPen myOutlinePen;
	myOutlinePen.setJoinStyle( Qt::RoundJoin );
	QBrush myBrush( QColor(0,0,0,0) );
	QColor backgroundColor(0,0,0,0);
	int outline = 0;
	int align = 1;
	
	int arrowType = 0, arrowSize = 0, arrowPos = 0;
	// after the arrow: the shape of the box, its border, the pointer, the shadow
	int shape = 0, radius = 25, border = 0, minW = 0, minH = 0, tipX = 30, tipY = 30, shadowSize = 0;
	QColor borderColor( 0, 0, 0 );

	QStringList sl = currentText.split("\n");
	while ( !sl.isEmpty() ) {
		if ( sl.last().trimmed().isEmpty() )
			sl.takeLast();
		else
			break;
	}
	if ( sl.count() ) {
		QStringList desc = sl[0].split("|");
		if ( desc.count() >= 9 ) {
			myFont.fromString( desc[0] );
			myFont.setPointSize( desc[1].toInt() );
			myFont.setBold( desc[2].toInt() );
			myFont.setItalic( desc[3].toInt() );

			QStringList fc = desc[4].split( "." );
			if ( fc.count() == 2 ) {
				QColor col;
				col.setNamedColor( fc[ 0 ] );
				col.setAlpha( fc[ 1 ].toInt() );
				myPen.setColor( col );
				myBrush.setColor( col );
			}
			
			QStringList bc = desc[5].split( "." );
			if ( bc.count() == 2 ) {
				backgroundColor.setNamedColor( bc[ 0 ] );
				backgroundColor.setAlpha( bc[ 1 ].toInt() );
			}
				
			align = desc[6].toInt();
			
			int osize = desc[7].toInt();
			if ( osize > 0 ) {					
				QStringList oc = desc[8].split( "." );
				if ( oc.count() == 2 ) {
					outline = osize;
					myOutlinePen.setWidth( osize );
					//myFont.setStyleStrategy( QFont::ForceOutline );
					QColor col;
					col.setNamedColor( oc[ 0 ] );
					col.setAlpha( oc[ 1 ].toInt() );
					myOutlinePen.setColor( col );
				}
			}
		}
		if ( desc.count() >= 12 ) {
			arrowType = desc[9].toInt();
			arrowSize = desc[10].toInt();
			arrowPos = desc[11].toInt();
		}
		if ( desc.count() >= 21 ) {
			shape = qBound( 0, desc[12].toInt(), 2 );
			radius = qBound( 0, desc[13].toInt(), 50 );
			border = qMax( 0, desc[14].toInt() );
			QStringList kc = desc[15].split( "." );
			if ( kc.count() == 2 ) {
				borderColor.setNamedColor( kc[0] );
				borderColor.setAlpha( kc[1].toInt() );
			}
			minW = qBound( 0, desc[16].toInt(), 100 );
			minH = qBound( 0, desc[17].toInt(), 100 );
			tipX = qBound( -100, desc[18].toInt(), 100 );
			tipY = qBound( -100, desc[19].toInt(), 100 );
			shadowSize = qBound( 0, desc[20].toInt(), 50 );
		}
		sl.takeFirst();
	}	
	
	QImage image( 10, 10, QImage::Format_ARGB32_Premultiplied );
	QPainter painter;
	painter.begin( &image );
	painter.setPen( myPen );
	painter.setBrush( myBrush );
	painter.setFont( myFont );
	QList<QRectF> br;
	QFontMetrics metrics( myFont );
	int h = sl.count() * metrics.lineSpacing();
	int w = 0;
	for ( int i = 0; i < sl.count(); ++i ) {
		QRectF minrect( 0, 0, 1, 1 );
		QRectF r = painter.boundingRect( minrect, Qt::AlignHCenter | Qt::AlignVCenter, sl[i] );
		if ( r.width() > w )
			w = r.width();
		br.append( r );
	}
	QRectF minrect( 0, 0, 1, 1 );
	int margin = qMax( painter.boundingRect( minrect, Qt::AlignHCenter | Qt::AlignVCenter, "M" ).width() / 3.0, 3.0 );
	
	painter.end();
	
	double x = ((double)outline + margin * 2) / 2.0;
	double y = x;
	w += 2 * x;
	h += 2 * y;
	if ( w > MAXW ) {
		x -= (w - MAXW) / 2.0;
		w = MAXW;
	}
	if ( h > MAXH ) {
		y -= (h - MAXH) / 2.0;
		h = MAXH;
	}
	
	// What the settings added after the arrow ask for is drawn with paths, and so is the pointer.
	// Without them, the box is drawn as it always was.
	bool extended = shape || border > 0 || minW > 0 || minH > 0 || shadowSize > 0 || arrowType == 5;
	QPointF polygon[7];
	int n = 0;
	int leftOffset = 0, topOffset = 0;
	int wMargin = 0, hMargin = 0;
	// the box with its pointer, in the picture
	QPainterPath bubble;
	int extendedWidth = 0, extendedHeight = 0;
	// room the text leaves on its sides when the box is larger than it
	double extraX = 0;
	if ( extended ) {
		double textW = w, textH = h;
		double boxW = qMax( textW, minW * MAXW / 100.0 );
		double boxH = qMax( textH, minH * MAXH / 100.0 );
		// the text must fit in the ellipse
		if ( shape == 2 ) {
			boxW = qMax( boxW, textW * 1.4 );
			boxH = qMax( boxH, textH * 1.4 );
		}
		w = qRound( qMin( MAXW, boxW ) );
		h = qRound( qMin( MAXH, boxH ) );
		extraX = ( w - textW ) / 2.0;
		y += ( h - textH ) / 2.0;

		QRectF r( 1, 1, w - 2, h - 2 );
		QPainterPath body;
		if ( shape == 1 ) {
			double rad = qMin( r.width(), r.height() ) * radius / 100.0;
			body.addRoundedRect( r, rad, rad );
		}
		else if ( shape == 2 )
			body.addEllipse( r );
		else
			body.addRect( r );

		QPointF center = r.center(), apex, toward;
		double s = h * arrowSize / 100.0;
		bool tail = true;
		switch ( arrowType ) {
			case 1:
				apex = QPointF( r.left() - s, qBound( r.top(), r.top() + r.height() * arrowPos / 100.0, r.bottom() ) );
				toward = QPointF( center.x(), apex.y() );
				break;
			case 2:
				apex = QPointF( r.right() + s, qBound( r.top(), r.top() + r.height() * arrowPos / 100.0, r.bottom() ) );
				toward = QPointF( center.x(), apex.y() );
				break;
			case 3:
				apex = QPointF( qBound( r.left(), r.left() + r.width() * arrowPos / 100.0, r.right() ), r.top() - s );
				toward = QPointF( apex.x(), center.y() );
				break;
			case 4:
				apex = QPointF( qBound( r.left(), r.left() + r.width() * arrowPos / 100.0, r.right() ), r.bottom() + s );
				toward = QPointF( apex.x(), center.y() );
				break;
			case 5:
				apex = center + QPointF( tipX * MAXW / 100.0, tipY * MAXH / 100.0 );
				toward = center;
				break;
			default:
				tail = false;
		}
		if ( tail && QLineF( apex, toward ).length() > 1 ) {
			// the base of the wedge is inside the box, so that both are one shape
			QPointF dir = QLineF( apex, toward ).unitVector().p2() - apex;
			double length = QLineF( apex, toward ).length();
			double t = 0;
			while ( t < length && !body.contains( apex + dir * t ) )
				t += 1.0;
			if ( t < length ) {
				double base = qMax( s, 4.0 );
				QPointF inside = apex + dir * ( t + base * 0.5 );
				QPointF side( -dir.y(), dir.x() );
				QPolygonF wedge;
				wedge << apex << inside + side * base / 2.0 << inside - side * base / 2.0;
				QPainterPath wedgePath;
				wedgePath.addPolygon( wedge );
				wedgePath.closeSubpath();
				body = body.united( wedgePath );
			}
		}

		// the image holds the box, the pointer, the border and the shadow
		double pad = border / 2.0 + 2 + ( shadowSize > 0 ? shadowSize * 0.4 + 10 : 0 );
		QRectF b = body.boundingRect().adjusted( -pad, -pad, pad, pad );
		if ( arrowType == 5 ) {
			// the box stays where the offset puts it, the pointer goes anywhere around
			double hx = qMax( center.x() - b.left(), b.right() - center.x() );
			double hy = qMax( center.y() - b.top(), b.bottom() - center.y() );
			b = QRectF( center.x() - hx, center.y() - hy, 2 * hx, 2 * hy );
		}
		b = b.intersected( QRectF( center.x() - MAXW, center.y() - MAXH, 2 * MAXW, 2 * MAXH ) );
		leftOffset = qRound( -b.left() );
		topOffset = qRound( -b.top() );
		extendedWidth = qMax( 1, qCeil( b.width() ) );
		extendedHeight = qMax( 1, qCeil( b.height() ) );
		bubble = body.translated( leftOffset, topOffset );
	}
	if ( arrowType && !extended )
		arrowSize = h * arrowSize / 100.0;
	if ( arrowType && !extended ) {
		switch (arrowType) {
			case 1: {
				leftOffset = arrowSize;
				wMargin = arrowSize;
				polygon[n].setX(1 + arrowSize);
				polygon[n++].setY(1);
				
				polygon[n].setY(qMax(1.0, qMin(h - 1.0, h * arrowPos / 100.0 - arrowSize / 2.0) ) );
				polygon[n++].setX(1 + arrowSize);
				polygon[n].setY(qMax(1.0, qMin(h - 1.0, h * arrowPos / 100.0) ) );
				polygon[n++].setX(1);
				polygon[n].setY(qMax(1.0, qMin(h - 1.0, h * arrowPos / 100.0 + arrowSize / 2.0) ) );
				polygon[n++].setX(1 + arrowSize);
				
				polygon[n].setX(1 + arrowSize);
				polygon[n++].setY(h - 1);
				polygon[n].setX(w - 1 + arrowSize);
				polygon[n++].setY(h - 1);
				polygon[n].setX(w - 1 + arrowSize);
				polygon[n++].setY(1);
				break;
			}
			case 2: {
				wMargin = arrowSize;
				polygon[n].setX(1);
				polygon[n++].setY(1);
				polygon[n].setX(1);
				polygon[n++].setY(h - 1);
				polygon[n].setX(w - 1);
				polygon[n++].setY(h - 1);
				
				polygon[n].setY(qMax(1.0, qMin(h - 1.0, h * arrowPos / 100.0 + arrowSize / 2.0) ) );
				polygon[n++].setX(w - 1);
				polygon[n].setY(qMax(1.0, qMin(h - 1.0, h * arrowPos / 100.0) ) );
				polygon[n++].setX(w - 1 + arrowSize);
				polygon[n].setY(qMax(1.0, qMin(h - 1.0, h * arrowPos / 100.0 - arrowSize / 2.0) ) );
				polygon[n++].setX(w - 1);
				
				polygon[n].setX(w - 1);
				polygon[n++].setY(1);
				break;
			}
			case 3: {
				topOffset = arrowSize;
				hMargin = arrowSize;
				polygon[n].setX(1);
				polygon[n++].setY(1 + arrowSize);
				polygon[n].setX(1);
				polygon[n++].setY(h - 1 + arrowSize);
				polygon[n].setX(w - 1);
				polygon[n++].setY(h - 1 + arrowSize);
				polygon[n].setX(w - 1);
				polygon[n++].setY(1 + arrowSize);
				
				polygon[n].setX(qMax(1.0, qMin(w - 1.0, w * arrowPos / 100.0 + arrowSize / 2.0) ) );
				polygon[n++].setY(1 + arrowSize);
				polygon[n].setX(qMax(1.0, qMin(w - 1.0, w * arrowPos / 100.0) ) );
				polygon[n++].setY(1);
				polygon[n].setX(qMax(1.0, qMin(w - 1.0, w * arrowPos / 100.0 - arrowSize / 2.0) ) );
				polygon[n++].setY(1 + arrowSize);
				break;
			}
			case 4: {
				hMargin = arrowSize;
				polygon[n].setX(1);
				polygon[n++].setY(1);
				polygon[n].setX(1);
				polygon[n++].setY(h - 1);
				
				polygon[n].setX(qMax(1.0, qMin(w - 1.0, w * arrowPos / 100.0 - arrowSize / 2.0) ) );
				polygon[n++].setY(h - 1);
				polygon[n].setX(qMax(1.0, qMin(w - 1.0, w * arrowPos / 100.0) ) );
				polygon[n++].setY(h - 1 + arrowSize);
				polygon[n].setX(qMax(1.0, qMin(w - 1.0, w * arrowPos / 100.0 + arrowSize / 2.0) ) );
				polygon[n++].setY(h - 1);
				
				polygon[n].setX(w - 1);
				polygon[n++].setY(h - 1);
				polygon[n].setX(w - 1);
				polygon[n++].setY(1);
				break;
			}
		}		
	}
	
	image = extended ? QImage( extendedWidth, extendedHeight, QImage::Format_ARGB32_Premultiplied )
		: QImage( w + wMargin, h + hMargin, QImage::Format_ARGB32_Premultiplied );
	QColor bk = myPen.color();
	bk.setAlpha(0);
	image.fill( bk );
	painter.begin( &image );
	painter.setRenderHints( QPainter::Antialiasing );
	// a soft shadow: drawn small and enlarged
	auto softShadow = [&]( const QPainterPath &path ) {
		const int shrink = 4;
		QImage small( qMax( 1, image.width() / shrink ), qMax( 1, image.height() / shrink ), QImage::Format_ARGB32_Premultiplied );
		small.fill( Qt::transparent );
		QPainter sp( &small );
		sp.setRenderHints( QPainter::Antialiasing );
		sp.scale( 1.0 / shrink, 1.0 / shrink );
		double offset = shadowSize * 0.4;
		sp.translate( offset, offset );
		sp.setPen( Qt::NoPen );
		sp.setBrush( QColor( 0, 0, 0, 170 ) );
		sp.drawPath( path );
		sp.end();
		painter.setRenderHint( QPainter::SmoothPixmapTransform );
		painter.drawImage( QRectF( 0, 0, image.width(), image.height() ), small );
	};
	bool boxShown = backgroundColor.alpha() > 0 || border > 0;
	if ( layer != MATTE && extended ) {
		if ( boxShown && shadowSize > 0 )
			softShadow( bubble );
		if ( backgroundColor.alpha() > 0 )
			painter.fillPath( bubble, backgroundColor );
		if ( border > 0 ) {
			QPen borderPen( borderColor, border );
			borderPen.setJoinStyle( Qt::RoundJoin );
			painter.setPen( borderPen );
			painter.setBrush( Qt::NoBrush );
			painter.drawPath( bubble );
		}
	}
	else if ( layer != MATTE && backgroundColor.alpha() > 0 ) {
		painter.setPen( QColor(0,0,0,0) );
		painter.setBrush( backgroundColor );
		if (arrowType) {
			painter.drawPolygon( polygon, 7 );
		}
		else {
			painter.drawRect( 1, 1, w - 2, h - 2 );
		}
	}	
	painter.setPen( myPen );
	painter.setBrush( myBrush );
	painter.setFont( myFont );

	QPainterPath myPath;
	
	for ( int i = 0; i < sl.count(); ++i ) {
		QPointF point( 0, y + topOffset + metrics.ascent() );
		switch ( align ) {
			case 2: {
				point.setX( leftOffset + (double)w / 2.0 - br[i].width() / 2.0 );
				break;
			}
			case 3: {
				point.setX( leftOffset + w - x - extraX - br[i].width() );
				break;
			}
			default: {
				point.setX( leftOffset + x + extraX );
				break;
			}
		}
		myPath.addText( point, myFont, sl[i] );
		y += metrics.lineSpacing();
	}
	
	if ( layer != MATTE && extended && shadowSize > 0 && !boxShown )
		softShadow( myPath );
	if ( layer != MATTE && outline ) {
		painter.setPen( myOutlinePen );
		painter.setBrush(Qt::NoBrush);
		painter.drawPath( myPath );
	}
	if ( layer != DECORATION ) {
		painter.setPen( Qt::NoPen );
		painter.setBrush( layer == MATTE ? QBrush( Qt::white ) : myBrush );
		painter.drawPath( myPath );
	}
	
	painter.end();
	
	double ra = MAXW / MAXH;
	double ar = (double)iwidth / (double)iheight;
	double sw, sh;
	if (ar < ra) {
		sh = image.height() * iheight / MAXH;
		sw = image.width() * iheight / MAXH;
	}
	else {
		sw = image.width() * iwidth / MAXW;
		sh = image.height() * iwidth / MAXW;
	}
	
	return new QImage(image.scaled( sw, sh, Qt::KeepAspectRatio, Qt::SmoothTransformation ));
}
