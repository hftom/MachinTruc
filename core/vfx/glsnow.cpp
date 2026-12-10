#include "vfx/glsnow.h"



MySnowEffect::MySnowEffect()
	: iwidth( 1 ),
	iheight( 1 ),
	time( 0 ),
	amount( 0.5 ),
	flake( 1 ),
	speed( 1 ),
	wind( 0.2 ),
	flutter( 0.5 ),
	blur( 0.5 ),
	mist( 0.3 ),
	tint( 0.2 ),
	ground( 0 ),
	buildup( 30 )
{
	register_float( "time", &time );
	register_float( "amount", &amount );
	register_float( "flake", &flake );
	register_float( "speed", &speed );
	register_float( "wind", &wind );
	register_float( "flutter", &flutter );
	register_float( "blur", &blur );
	register_float( "mist", &mist );
	register_float( "tint", &tint );
	register_float( "ground", &ground );
	register_float( "buildup", &buildup );
}



GLSnow::GLSnow( QString id, QString name ) : GLFilter( id, name )
{
	amount = addParameter( "amount", tr("Snow:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, true );
	flake = addParameter( "flake", tr("Size of the flakes:"), Parameter::PDOUBLE, 1.0, 0.5, 2.0, true );
	speed = addParameter( "speed", tr("Speed:"), Parameter::PDOUBLE, 1.0, 0.0, 3.0, true );
	wind = addParameter( "wind", tr("Wind:"), Parameter::PDOUBLE, 0.2, -1.0, 1.0, true );
	flutter = addParameter( "flutter", tr("Flutter:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, true );
	blur = addParameter( "blur", tr("Blur of the flakes:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, true );
	mist = addParameter( "mist", tr("Mist:"), Parameter::PDOUBLE, 0.3, 0.0, 1.0, true );
	tint = addParameter( "tint", tr("Cold tint:"), Parameter::PDOUBLE, 0.2, 0.0, 1.0, true );
	ground = addParameter( "ground", tr("Snow on the ground:"), Parameter::PDOUBLE, 0.0, 0.0, 1.0, true );
	buildup = addParameter( "buildup", tr("Build-up time (s):"), Parameter::PDOUBLE, 30.0, 2.0, 300.0, false );
}



bool GLSnow::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( src );
	Q_UNUSED( p );
	Effect *e = el.first();
	bool ok = e->set_float( "time", pts / MICROSECOND );
	ok = e->set_float( "amount", getParamValue( amount, pts ).toFloat() ) && ok;
	ok = e->set_float( "flake", getParamValue( flake, pts ).toFloat() ) && ok;
	ok = e->set_float( "speed", getParamValue( speed, pts ).toFloat() ) && ok;
	ok = e->set_float( "wind", getParamValue( wind, pts ).toFloat() ) && ok;
	ok = e->set_float( "flutter", getParamValue( flutter, pts ).toFloat() ) && ok;
	ok = e->set_float( "blur", getParamValue( blur, pts ).toFloat() ) && ok;
	ok = e->set_float( "mist", getParamValue( mist, pts ).toFloat() ) && ok;
	ok = e->set_float( "tint", getParamValue( tint, pts ).toFloat() ) && ok;
	ok = e->set_float( "ground", getParamValue( ground, pts ).toFloat() ) && ok;
	ok = e->set_float( "buildup", getParamValue( buildup ).toFloat() ) && ok;
	return ok;
}



QList<Effect*> GLSnow::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MySnowEffect() );
	return list;
}
