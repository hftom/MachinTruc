#include "glcrosszoom.h"



GLCrossZoom::GLCrossZoom( QString id, QString name ) : GLFilter( id, name )
{
	position = addParameter( "position", tr("Position:"), Parameter::PDOUBLE, 0.0, 0.0, 1.0, true );
	position->hidden = true;
	position->graph.keys.append( AnimationKey( AnimationKey::CURVE, 0, 0 ) );
	position->graph.keys.append( AnimationKey( AnimationKey::CURVE, 1, 1 ) );
	zoom = addParameter( "zoom", tr("Zoom:"), Parameter::PDOUBLE, 0.6, 0.05, 3.0, false );
	blur = addParameter( "blur", tr("Motion blur:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, false );
	addCurveParameter();
}



bool GLCrossZoom::process( const QList<Effect*> &el, double pts, Frame *first, Frame *second, Profile *p )
{
	Q_UNUSED( first );
	Q_UNUSED( second );
	Q_UNUSED( p );
	Effect *e = el[0];
	return e->set_float( "position", getParamValue( position, pts ).toFloat() )
		&& e->set_float( "zoom", getParamValue( zoom ).toFloat() )
		&& e->set_float( "blur", getParamValue( blur ).toFloat() );
}



QList<Effect*> GLCrossZoom::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MyCrossZoomEffect() );
	return list;
}
