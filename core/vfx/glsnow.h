#ifndef GLSNOW_H
#define GLSNOW_H

#include <movit/effect_util.h>

#include "vfx/glfilter.h"



// snow falling in front of the picture, in seven depths, from the specks far away to the big soft
// flakes near the camera
class MySnowEffect : public Effect {
public:
	MySnowEffect();
	std::string effect_type_id() const { return "MySnowEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader( "snow.frag" ); }
	// it looks at the picture where each flake is, to light it
	virtual bool needs_texture_bounce() const { return true; }

	virtual void inform_input_size( unsigned, unsigned width, unsigned height ) {
		iwidth = width;
		iheight = height;
	}

	virtual void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num ) {
		Effect::set_gl_state( glsl_program_num, prefix, sampler_num );
		float size[2] = { iwidth, iheight };
		set_uniform_vec2( glsl_program_num, prefix, "size", size );
	}

private:
	float iwidth, iheight;
	float time, amount, flake, speed, wind, flutter, blur, mist, tint, ground, buildup;
};



class GLSnow : public GLFilter
{
	Q_OBJECT
public:
	GLSnow( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	Parameter *amount, *flake, *speed, *wind, *flutter, *blur, *mist, *tint, *ground, *buildup;
};

#endif // GLSNOW_H
