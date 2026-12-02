#include "vfx/gllut.h"



GLLut::GLLut( QString id, QString name ) : GLFilter( id, name )
{
	// min holds the values of the built-in choices, max their labels,
	// in the order of CubeLut::builtinIds()
	QStringList labels;
	labels << tr("Teal and orange") << tr("Warm") << tr("Cool") << tr("Contrasted black and white")
		<< tr("Sepia") << tr("Faded film") << tr("Bleach bypass") << tr("Vivid");
	table = addParameter( "table", tr("Style:"), Parameter::PFILECHOICE, "builtin:teal_orange", CubeLut::builtinIds(), labels, false );
	intensity = addParameter( "intensity", tr("Intensity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
}



bool GLLut::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( src );
	Q_UNUSED( p );
	LutEffect *e = (LutEffect*)el[0];
	// an unreadable file leaves the image untouched
	bool ok = e->setTable( getParamValue( table ).toString() );
	return e->set_float( "intensity", ok ? getParamValue( intensity, pts ).toFloat() : 0.0f );
}



QList<Effect*> GLLut::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new LutEffect() );
	return list;
}



LutEffect::LutEffect() : intensity( 0 ), reload( true )
{
	register_float( "intensity", &intensity );
	glGenTextures( 1, &texnum );
}



LutEffect::~LutEffect()
{
	glDeleteTextures( 1, &texnum );
}



bool LutEffect::setTable( const QString &id )
{
	if ( id != currentId ) {
		currentId = id;
		lut = CubeLut::load( id );
		reload = true;
	}
	return !lut.isNull();
}



void LutEffect::set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num )
{
	Effect::set_gl_state( glsl_program_num, prefix, sampler_num );

	glActiveTexture( GL_TEXTURE0 + *sampler_num );
	glBindTexture( GL_TEXTURE_3D, texnum );

	if ( reload && !lut.isNull() ) {
		glTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		glTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		glTexParameteri( GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE );
		glTexImage3D( GL_TEXTURE_3D, 0, GL_RGB16F, lut->size, lut->size, lut->size, 0, GL_RGB, GL_FLOAT, lut->data.constData() );
		reload = false;
	}

	set_uniform_int( glsl_program_num, prefix, "table", *sampler_num );
	++*sampler_num;

	float size = 2, min[3] = { 0, 0, 0 }, range[3] = { 1, 1, 1 };
	if ( !lut.isNull() ) {
		size = lut->size;
		for ( int i = 0; i < 3; ++i ) {
			min[i] = lut->domainMin[i];
			range[i] = lut->domainMax[i] - lut->domainMin[i];
		}
	}
	set_uniform_float( glsl_program_num, prefix, "size", size );
	set_uniform_vec3( glsl_program_num, prefix, "domain_min", min );
	set_uniform_vec3( glsl_program_num, prefix, "domain_range", range );
}
