#include <QCryptographicHash>

#include "engine/util.h"
#include "vfx/glcustom.h"



GLCustom::GLCustom( QString id, QString name ) : GLFilter( id, name )
{
	// ATTENTION: the name _MUST_ be "editor"
	editor = addParameter( "editor", tr("Editor:"), Parameter::PSHADEREDIT, getDefaultShader(), "", "", false );
	setCustomParams( getDefaultShader() );
}



GLCustom::~GLCustom()
{
	qDeleteAll( retired );
}



QString GLCustom::getDefaultShader()
{
	QString shader = "vec4 FUNCNAME( vec2 tc ) {\n";
	shader += "	if ( tc.x > 0.5 )\n";
	shader += "		tc.x = 1.0 - tc.x;\n";
	shader += "	return INPUT( tc );\n";
	shader += "}\n";
	return shader;
}



QString GLCustom::getFilterName()
{
	if ( !shaderName.isEmpty() )
		return shaderName;
	return Filter::getFilterName();
}



void GLCustom::setCustomParams( QString shader )
{
	QMutexLocker ml( &mutex );
	// they leave the effect, not the memory: the history of the edits holds them
	detachParameters( shaderParams );
	retired += shaderParams;
	shaderParams.clear();
	// the one of the same name and type which was there, with the properties of the new text
	auto take = [this]( const Parameter &p ) -> Parameter* {
		for ( int i = 0; i < retired.count(); ++i ) {
			Parameter *r = retired.at( i );
			if ( r->id == p.id && r->type == p.type ) {
				retired.removeAt( i );
				r->name = p.name;
				r->defValue = p.defValue;
				r->min = p.min;
				r->max = p.max;
				r->keyframeable = p.keyframeable;
				r->value = p.defValue;
				r->graph.keys.clear();
				adoptParameter( r );
				return r;
			}
		}
		return NULL;
	};
	int faulty;
	QList<Parameter> list = Parameter::parseShaderParams( shader, faulty );
	QStringList seen;
	for ( int i = 0; i < list.count(); ++i ) {
		Parameter p = list.at(i);
		// a name of the effect, or one already taken by the text: it is left out
		if ( customParamIdReserved( p.id ) || seen.contains( p.id ) )
			continue;
		seen << p.id;
		if ( p.type == Parameter::PDOUBLE ) {
			Parameter *sp = take( p );
			if ( !sp )
				sp = addParameter( p.id, p.name, p.type, p.defValue, p.min, p.max, p.keyframeable );
			shaderParams.append( sp );
		}
		else if ( p.type == Parameter::PRGBCOLOR || p.type == Parameter::PRGBACOLOR ) {
			// a color has no range: its limits are its default
			Parameter colorLimits = p;
			colorLimits.min = colorLimits.max = p.defValue;
			colorLimits.keyframeable = false;
			Parameter *sp = take( colorLimits );
			if ( !sp )
				sp = addParameter( p.id, p.name, p.type, p.defValue, p.defValue, p.defValue, false );
			shaderParams.append( sp );
		}
	}
	shaderName = Parameter::getShaderName( shader );
}



QString GLCustom::getDescriptor( double pts, Frame *src, Profile *p )
{
	Q_UNUSED( pts );
	Q_UNUSED( src );
	Q_UNUSED( p );
	QMutexLocker ml( &mutex );
	QString shader = getParamValue( editor ).toString();
	if ( shader != currentShader || descriptor.isEmpty() ) {
		currentShader = shader;
		// the chain is shared by every filter with the same descriptor, so it has to tell the shaders apart
		descriptor = QString( "%1 %2" ).arg( getIdentifier(), QString( QCryptographicHash::hash( shader.toUtf8(), QCryptographicHash::Md5 ).toHex() ) );
	}
	return descriptor;
}



bool GLCustom::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	QMutexLocker ml( &mutex );
	Q_UNUSED( p );

	bool ok = true;
	Effect *e = el.at(0);
	for ( int i = 0; i < shaderParams.count(); ++i ) {
		Parameter *param = shaderParams.at( i );
		if ( param->type == Parameter::PDOUBLE )
			ok &= e->set_float( param->id.toLatin1().data(), getParamValue( param, pts ).toFloat() );
		else if ( param->type == Parameter::PRGBCOLOR ) {
			QColor c = getParamValue( param ).value<QColor>();
			// convert gamma
			sRgbColorToLinear( c );
			RGBTriplet col = RGBTriplet( c.redF(), c.greenF(), c.blueF() );
			ok &= e->set_vec3( param->id.toLatin1().data(), (float*)&col );
		}
		else if ( param->type == Parameter::PRGBACOLOR ) {
			QColor c = getParamValue( param ).value<QColor>();
			// convert gamma and premultiply
			sRgbColorToPremultipliedLinear( c );
			RGBATuple col = RGBATuple( c.redF(), c.greenF(), c.blueF(), c.alphaF() );
			ok &= e->set_vec4( param->id.toLatin1().data(), (float*)&col );
		}
	}
		
	float ts[2] = { 1.0f / src->glWidth, 1.0f / src->glHeight };
	return ok && e->set_float( "time", src->pts() / MICROSECOND )
		&& e->set_vec2( "texelSize", ts );
}



QList<Effect*> GLCustom::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MCustomEffect( currentShader ) );
	return list;
}
