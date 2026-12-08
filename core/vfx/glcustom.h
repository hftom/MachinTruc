#ifndef GLCUSTOM_H
#define GLCUSTOM_H

#include <movit/effect_util.h>

#include "vfx/glfilter.h"



class DynamicParam
{
public:
	DynamicParam() {
		f[0] = f[1] = f[2] = f[3] = 0.0f;
	}

	float f[4];
};
	



// The names which a //PARAM line cannot take: the editor is a parameter of the effect, the others are given to the shader.
inline bool customParamIdReserved( const QString &id )
{
	return id == "editor" || id == "time" || id == "texelSize";
}



class MCustomEffect : public Effect
{
public:
	MCustomEffect( QString shader ) : time( 0 ), texelSize( 1, 1 ) {
		register_float( "time", &time );
		register_vec2( "texelSize", (float*)&texelSize );
		
		int faulty;
		QList<Parameter> list = Parameter::parseShaderParams( shader, faulty );
		for ( int i = 0; i < list.count(); ++i ) {
			Parameter p = list.at(i);
			if ( customParamIdReserved( p.id ) )
				continue;
			if ( p.type == Parameter::PDOUBLE ) {
				dynParams.append( DynamicParam() );
				register_float( p.id.toLatin1().data(), &dynParams.last().f[0] );
			}
			else if ( p.type == Parameter::PRGBCOLOR ) {
				dynParams.append( DynamicParam() );
				register_vec3( p.id.toLatin1().data(), &dynParams.last().f[0] );
			}
			else if ( p.type == Parameter::PRGBACOLOR ) {
				dynParams.append( DynamicParam() );
				register_vec4( p.id.toLatin1().data(), &dynParams.last().f[0] );
			}
		}
		shaderText = shader;
	}
	std::string effect_type_id() const { return "MCustomEffect"; }
	std::string output_fragment_shader() { return shaderText.toLatin1().data(); }
	
private:
	float time;
	Point2D texelSize;
	QList<DynamicParam> dynParams;
	QString shaderText;
};



class GLCustom : public GLFilter
{
	Q_OBJECT
public:
	GLCustom( QString id, QString name );
	~GLCustom();

	virtual bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	virtual QString getDescriptor( double pts, Frame *src, Profile *p );
	virtual QString getFilterName();

	virtual QList<Effect*> getMovitEffects();
	
	void setCustomParams( QString shader );
	// the text of the shader, which is the value of the editor (the first of the parameters, the others are those of the text)
	QString shaderText() { return getParamValue( editor ).toString(); }
	static QString getDefaultShader();
	
private:
	Parameter *editor;
	QList<Parameter*> shaderParams;
	// What the history of the edits of the effect holds are parameters: the ones which a new text of the shader takes away are
	// kept here, and given back when the text has them again, so that what the history points to is always there.
	QList<Parameter*> retired;
	QString currentShader;
	QString descriptor;
	QString shaderName;
	
	QMutex mutex;
};

#endif // GLCUSTOM_H
