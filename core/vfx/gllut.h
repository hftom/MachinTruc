#ifndef GLLUT_H
#define GLLUT_H

#include <movit/effect.h>
#include <movit/effect_util.h>

#include "vfx/glfilter.h"
#include "vfx/cubelut.h"



class LutEffect : public Effect {
public:
	LutEffect();
	~LutEffect();

	virtual std::string effect_type_id() const { return "LutEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("lut.frag"); }

	virtual void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num );

	// returns false if there is no usable table
	bool setTable( const QString &id );

private:
	float intensity;
	GLuint texnum;
	QString currentId;
	QSharedPointer<CubeLut> lut;
	bool reload;
};



class GLLut : public GLFilter
{
	Q_OBJECT
public:
	GLLut( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	Parameter *table, *intensity;
};

#endif //GLLUT_H
