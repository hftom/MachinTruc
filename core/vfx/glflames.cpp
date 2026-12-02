#include "vfx/glflames.h"



GLFlames::GLFlames( QString id, QString name ) : GLFilter( id, name )
{
	height = addParameter( "height", tr("Height:"), Parameter::PDOUBLE, 12.0, 0.0, 50.0, true, "%" );
	intensity = addParameter( "intensity", tr("Intensity:"), Parameter::PDOUBLE, 1.0, 0.0, 4.0, true );
	turbulence = addParameter( "turbulence", tr("Turbulence:"), Parameter::PDOUBLE, 1.0, 0.0, 2.0, true );
	// not animatable: a varying speed would make the flames jump
	speed = addParameter( "speed", tr("Speed:"), Parameter::PDOUBLE, 1.0, 0.0, 3.0, false );
	fromBottom = addBooleanParameter( "fromBottom", tr("From the bottom of the image"), 0 );
}



bool GLFlames::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( p );
	double h = getParamValue( height, pts ).toDouble() / 100.0;
	bool bottom = getParamValue( fromBottom ).toInt();
	// the blurred image is not used by the fire burning from the bottom
	double radius = bottom ? 0.1 : qMax( 0.1, src->glHeight * h * 0.1 );
	Effect *e = el[0];
	return e->set_float( "time", pts / MICROSECOND * getParamValue( speed ).toDouble() )
		&& e->set_float( "height", h )
		// the blur has to be wide enough to hide the sampling steps of the shader
		&& e->set_float( "radius", radius )
		&& e->set_float( "bottom", bottom ? 1.0f : 0.0f )
		&& e->set_float( "intensity", getParamValue( intensity, pts ).toFloat() )
		&& e->set_float( "turbulence", getParamValue( turbulence, pts ).toFloat() );
}



QList<Effect*> GLFlames::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new FlamesEffect() );
	return list;
}
