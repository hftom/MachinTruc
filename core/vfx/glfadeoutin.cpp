#include "glfadeoutin.h"
#include "engine/util.h"



GLFadeOutIn::GLFadeOutIn( QString id, QString name ) : GLFilter( id, name )
{
	pause = addParameter( "pause", tr("Length of the color:"), Parameter::PDOUBLE, 0.0, 0.0, 0.5, false );
	color = addParameter( "color", tr("Color:"), Parameter::PPICKCOLOR, QColor::fromRgbF( 0, 0, 0 ), "", "", false );
	addCurveParameter();
}



bool GLFadeOutIn::process( const QList<Effect*> &el, double pts, Frame *first, Frame *second, Profile *p )
{
	Q_UNUSED( first );
	Q_UNUSED( second );
	Q_UNUSED( p );
	double npts = getNormalizedTime( pts );
	double lpause = getParamValue( pause ).toDouble();
	double opacity = 0.0;
	if ( npts <= 0.5 - lpause / 2.0 ) {
		opacity = 1.0 - ease( (npts * 2.0) / (1.0 - lpause) );
	}
	else if ( npts >= 0.5 + lpause / 2.0 ) {
		opacity = ease( (npts - 0.5 - lpause / 2.0) * 2.0 / (1.0 - lpause) );
	}
	
	Effect *e = el[0];
	// the color is chosen as it is seen: in the gamma of the picture, and the effect works in linear light
	QColor c = getParamValue( color ).value<QColor>();
	sRgbColorToLinear( c );
	RGBTriplet col = RGBTriplet( c.redF(), c.greenF(), c.blueF() );
	return e->set_float( "show_second", npts > 0.5 ? 1 : 0 )
		&& e->set_float( "opacity", opacity )
		&& e->set_vec3( "color", (float*)&col );
}



QList<Effect*> GLFadeOutIn::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MyFadeOutInEffect() );
	return list;
}
