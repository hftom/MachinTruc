#include "vfx/glcurves.h"



GLCurves::GLCurves( QString id, QString name ) : GLFilter( id, name )
{
	curves = addParameter( "curves", tr("Curves:"), Parameter::PCURVES, CurveSet().toString(), "", "", false );
	intensity = addParameter( "intensity", tr("Intensity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
}



bool GLCurves::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( src );
	Q_UNUSED( p );
	CurvesEffect *e = (CurvesEffect*)el[0];
	e->setCurves( getParamValue( curves ).toString() );
	return e->set_float( "intensity", getParamValue( intensity, pts ).toFloat() );
}



QList<Effect*> GLCurves::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new CurvesEffect() );
	return list;
}



CurvesEffect::CurvesEffect() : intensity( 1 ), reload( false )
{
	register_float( "intensity", &intensity );
	glGenTextures( 1, &texnum );
	// never leave the table empty
	current = "-";
	setCurves( QString() );
}



CurvesEffect::~CurvesEffect()
{
	glDeleteTextures( 1, &texnum );
}



void CurvesEffect::setCurves( const QString &s )
{
	if ( s == current )
		return;
	current = s;
	CurveSet set = CurveSet::fromString( s );
	for ( int i = 0; i < SIZE; ++i ) {
		double x = (double)i / (SIZE - 1);
		for ( int c = 0; c < 3; ++c )
			table[i * 3 + c] = set.valueAt( CurveSet::RED + c, x );
	}
	reload = true;
}



void CurvesEffect::set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num )
{
	Effect::set_gl_state( glsl_program_num, prefix, sampler_num );

	glActiveTexture( GL_TEXTURE0 + *sampler_num );
	glBindTexture( GL_TEXTURE_2D, texnum );
	if ( reload ) {
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGB16F, SIZE, 1, 0, GL_RGB, GL_FLOAT, table );
		reload = false;
	}
	set_uniform_int( glsl_program_num, prefix, "table", *sampler_num );
	++*sampler_num;
}
