#ifndef GLCURVES_H
#define GLCURVES_H

#include <movit/effect.h>
#include <movit/effect_util.h>

#include "vfx/glfilter.h"
#include "vfx/curves.h"



class CurvesEffect : public Effect {
public:
	CurvesEffect();
	~CurvesEffect();

	virtual std::string effect_type_id() const { return "CurvesEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("curves.frag"); }

	virtual void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num );

	void setCurves( const QString &s );

private:
	enum { SIZE = 1024 };

	float intensity;
	GLuint texnum;
	QString current;
	float table[SIZE * 3];
	bool reload;
};



class GLCurves : public GLFilter
{
	Q_OBJECT
public:
	GLCurves( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	Parameter *curves, *intensity;
};

#endif //GLCURVES_H
