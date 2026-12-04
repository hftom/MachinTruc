#include <movit/padding_effect.h>
#include "vfx/glcrop.h"



GLCrop::GLCrop( QString id, QString name ) : GLFilter( id, name ),
	ptop( 0 ),
	pleft( 0 ),
	pright( 0 ),
	pbottom( 0 ),
	shownLeft( 0 ),
	shownRight( 0 ),
	shownTop( 0 ),
	shownBottom( 0 )
{
	left = addParameter( "left", tr("Left:"), Parameter::PDOUBLE, 0.0, 0.0, 100.0, true, "%" );
	right = addParameter( "right", tr("Right:"), Parameter::PDOUBLE, 0.0, 0.0, 100.0, true, "%" );
	top = addParameter( "top", tr("Top:"), Parameter::PDOUBLE, 0.0, 0.0, 100.0, true, "%" );
	bottom = addParameter( "bottom", tr("Bottom:"), Parameter::PDOUBLE, 0.0, 0.0, 100.0, true, "%" );
}



GLCrop::~GLCrop()
{
}



void GLCrop::preProcess( double pts, Frame *src, Profile *p )
{
	Q_UNUSED( p );

	shownLeft = getParamValue( left, pts ).toDouble();
	shownRight = getParamValue( right, pts ).toDouble();
	shownTop = getParamValue( top, pts ).toDouble();
	shownBottom = getParamValue( bottom, pts ).toDouble();
	pleft = shownLeft * src->glWidth / 100.0;
	pright = shownRight * src->glWidth / 100.0;
	ptop = shownTop * src->glHeight / 100.0;
	pbottom = shownBottom * src->glHeight / 100.0;
	ovdReference = QSizeF( src->glWidth, src->glHeight );
	if ( isEdited( src ) )
		return;
	src->glWidth = qMax( src->glWidth - pleft - pright, 1.0 );
	src->glHeight = qMax( src->glHeight - ptop - pbottom, 1.0 );
}



QString GLCrop::getDescriptor( double pts, Frame *src, Profile *p )
{
	preProcess( pts, src, p );
	return getIdentifier();
}



bool GLCrop::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	double glw = src->glWidth;
	double glh = src->glHeight;

	preProcess( pts, src, p );
	Effect *e = el[0];

	if ( isEdited( src ) ) {
		double w = qMax( glw - pleft - pright, 1.0 );
		double h = qMax( glh - ptop - pbottom, 1.0 );
		src->glOVD = FilterTransform::SCALE | FilterTransform::STRETCH | FilterTransform::DIM;
		src->glOVDRect = QRectF( -w / 2.0, -h / 2.0, w, h );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::SCALE, 1.0, 1.0 ) );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, (pleft - pright) / 2.0, (ptop - pbottom) / 2.0 ) );
		return e->set_int( "width", glw )
			&& e->set_int( "height", glh )
			&& e->set_float( "top", 0 )
			&& e->set_float( "left", 0 );
	}
	
	if ( src->glOVD ) {
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, (glw - src->glWidth) / 2.0 - pleft, (glh - src->glHeight) / 2.0 - ptop ) );
	}

	return e->set_int( "width", src->glWidth )
		&& e->set_int( "height", src->glHeight )
		&& e->set_float( "top", -ptop )
		&& e->set_float( "left", -pleft );
}



void GLCrop::ovdUpdate( QString type, QVariant val )
{
	double width = ovdReference.width(), height = ovdReference.height();
	if ( width <= 0 || height <= 0 )
		return;
	// a side or corner is dragged: its size, then its center
	if ( type == "stretch" ) {
		ovdSize = QSizeF( val.toPointF().x(), val.toPointF().y() );
		return;
	}
	if ( type != "translate" )
		return;

	QPointF center = val.toPointF();
	if ( ovdSize.isValid() ) {
		QRectF kept( center.x() - ovdSize.width() / 2.0, center.y() - ovdSize.height() / 2.0, ovdSize.width(), ovdSize.height() );
		setEdges( kept );
		ovdSize = QSizeF();
	}
	else {
		// moving the frame keeps its size and stays in the picture
		double w = width * (100.0 - shownLeft - shownRight) / 100.0;
		double h = height * (100.0 - shownTop - shownBottom) / 100.0;
		double x = qBound( -(width - w) / 2.0, center.x(), (width - w) / 2.0 );
		double y = qBound( -(height - h) / 2.0, center.y(), (height - h) / 2.0 );
		setEdges( QRectF( x - w / 2.0, y - h / 2.0, w, h ) );
	}
}



// kept: the part of the picture, in pixels from its center
void GLCrop::setEdges( const QRectF &kept )
{
	double width = ovdReference.width(), height = ovdReference.height();
	// at least one percent of the picture is kept
	double l = qBound( 0.0, (kept.left() + width / 2.0) * 100.0 / width, 99.0 );
	double r = qBound( 0.0, (width / 2.0 - kept.right()) * 100.0 / width, 99.0 - l );
	double t = qBound( 0.0, (kept.top() + height / 2.0) * 100.0 / height, 99.0 );
	double b = qBound( 0.0, (height / 2.0 - kept.bottom()) * 100.0 / height, 99.0 - t );

	// an animated edge is only changed in the animation editor
	Parameter *params[4] = { left, right, top, bottom };
	double values[4] = { l, r, t, b };
	double *shown[4] = { &shownLeft, &shownRight, &shownTop, &shownBottom };
	for ( int i = 0; i < 4; ++i ) {
		if ( params[i]->graph.keys.count() )
			continue;
		params[i]->value = values[i];
		*shown[i] = values[i];
	}
}



QList<Effect*> GLCrop::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new PaddingEffect() );
	return list;
}
