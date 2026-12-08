#include <math.h>

#include "glwipe.h"



GLWipe::GLWipe( QString id, QString name ) : GLFilter( id, name )
{
	position = addParameter( "position", tr("Position:"), Parameter::PDOUBLE, 0.0, 0.0, 1.0, true );
	position->hidden = true;
	position->graph.keys.append( AnimationKey( AnimationKey::CURVE, 0, 0 ) );
	position->graph.keys.append( AnimationKey( AnimationKey::CURVE, 1, 1 ) );
	shape = addParameter( "shape", tr("Shape:"), Parameter::PCHOICE, 0, 0,
		QStringList() << tr("Line") << tr("Circle") << tr("Clock") << tr("Rectangle") << tr("Diamond") << tr("Blinds"), false );
	angle = addParameter( "angle", tr("Angle:"), Parameter::PDOUBLE, 0.0, 0.0, 360.0, false, "°" );
	softness = addParameter( "softness", tr("Soft edge:"), Parameter::PDOUBLE, 0.1, 0.0, 1.0, false );
	invert = addBooleanParameter( "invert", tr("Closing"), 0 );
	count = addParameter( "count", tr("Blinds:"), Parameter::PINT, 8, 2, 60, false );
	// the line and the blinds have a direction, the shapes which grow from the middle can be closing
	angle->dependsOn = "shape";
	angle->shownFor << 0 << 5;
	count->dependsOn = "shape";
	count->shownFor << 5;
	invert->dependsOn = "shape";
	invert->shownFor << 1 << 3 << 4;
	addCurveParameter();
}



bool GLWipe::process( const QList<Effect*> &el, double pts, Frame *first, Frame *second, Profile *p )
{
	Q_UNUSED( second );
	Q_UNUSED( p );
	// the shape is made in square pixels
	double aspect = 16.0 / 9.0;
	if ( first->glHeight > 0 && first->glWidth > 0 )
		aspect = first->glWidth * (first->glSAR > 0 ? first->glSAR : 1.0) / first->glHeight;
	Effect *e = el[0];
	return e->set_int( "shape", getParamValue( shape ).toInt() )
		&& e->set_int( "invert", getParamValue( invert ).toInt() )
		&& e->set_float( "position", getParamValue( position, pts ).toFloat() )
		&& e->set_float( "angle", getParamValue( angle ).toFloat() * M_PI / 180.0 )
		&& e->set_float( "softness", getParamValue( softness ).toFloat() )
		&& e->set_float( "count", getParamValue( count ).toFloat() )
		&& e->set_float( "aspect", aspect );
}



QList<Effect*> GLWipe::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MyWipeEffect() );
	return list;
}
