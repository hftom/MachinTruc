#include "vfx/gloldfilm.h"



MyOldFilmEffect::MyOldFilmEffect()
	: iwidth( 1 ),
	iheight( 1 ),
	time( 0 ),
	grain( 0.5 ),
	scratches( 0.5 ),
	dust( 0.5 ),
	flicker( 0.4 ),
	jitter( 0.3 ),
	vignette( 0.5 ),
	sepia( 0.5 ),
	desaturate( 0.5 ),
	fps( 18 )
{
	register_float( "time", &time );
	register_float( "grain", &grain );
	register_float( "scratches", &scratches );
	register_float( "dust", &dust );
	register_float( "flicker", &flicker );
	register_float( "jitter", &jitter );
	register_float( "vignette", &vignette );
	register_float( "sepia", &sepia );
	register_float( "desaturate", &desaturate );
	register_float( "fps", &fps );
}



GLOldFilm::GLOldFilm( QString id, QString name ) : GLFilter( id, name )
{
	desaturate = addParameter( "desaturate", tr("Faded colors:"), Parameter::PDOUBLE, 0.4, 0.0, 1.0, true );
	sepia = addParameter( "sepia", tr("Sepia:"), Parameter::PDOUBLE, 0.6, 0.0, 1.0, true );
	grain = addParameter( "grain", tr("Grain:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, true );
	scratches = addParameter( "scratches", tr("Scratches:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, true );
	dust = addParameter( "dust", tr("Dust:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, true );
	flicker = addParameter( "flicker", tr("Flicker:"), Parameter::PDOUBLE, 0.4, 0.0, 1.0, true );
	jitter = addParameter( "jitter", tr("Jumping picture:"), Parameter::PDOUBLE, 0.3, 0.0, 1.0, true );
	vignette = addParameter( "vignette", tr("Dark corners:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, true );
	fps = addParameter( "fps", tr("Film speed (images per second):"), Parameter::PDOUBLE, 18.0, 6.0, 30.0, false );
}



bool GLOldFilm::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( src );
	Q_UNUSED( p );
	Effect *e = el.first();
	bool ok = e->set_float( "time", pts / MICROSECOND );
	ok = e->set_float( "grain", getParamValue( grain, pts ).toFloat() ) && ok;
	ok = e->set_float( "scratches", getParamValue( scratches, pts ).toFloat() ) && ok;
	ok = e->set_float( "dust", getParamValue( dust, pts ).toFloat() ) && ok;
	ok = e->set_float( "flicker", getParamValue( flicker, pts ).toFloat() ) && ok;
	ok = e->set_float( "jitter", getParamValue( jitter, pts ).toFloat() ) && ok;
	ok = e->set_float( "vignette", getParamValue( vignette, pts ).toFloat() ) && ok;
	ok = e->set_float( "sepia", getParamValue( sepia, pts ).toFloat() ) && ok;
	ok = e->set_float( "desaturate", getParamValue( desaturate, pts ).toFloat() ) && ok;
	ok = e->set_float( "fps", getParamValue( fps ).toFloat() ) && ok;
	return ok;
}



QList<Effect*> GLOldFilm::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MyOldFilmEffect() );
	return list;
}
