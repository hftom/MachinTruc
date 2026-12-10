#ifndef GLRAINONGLASS_H
#define GLRAINONGLASS_H

#include <movit/blur_effect.h>
#include <movit/effect_util.h>

#include "vfx/glfilter.h"



// The shader of the rain: the picture and the picture blurred (the fog on the glass) are its two inputs.
class MyRainOnGlassCore : public Effect {
public:
	MyRainOnGlassCore();
	std::string effect_type_id() const { return "MyRainOnGlassCore"; }
	std::string output_fragment_shader() { return GLFilter::getShader( "rain_on_glass.frag" ); }
	// it looks at the picture at other places than the one it draws
	virtual bool needs_texture_bounce() const { return true; }
	virtual unsigned num_inputs() const { return 2; }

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
	float time, amount, dropsize, speed, fallspeed, runs, refraction, trails, droplets, tint;
};



// What the chain is given: it makes the blurred picture and the shader, which it puts in its place.
class MyRainOnGlassEffect : public Effect {
public:
	MyRainOnGlassEffect();
	std::string effect_type_id() const { return "MyRainOnGlassEffect"; }
	std::string output_fragment_shader() { assert( false ); return ""; }
	virtual void rewrite_graph( EffectChain *graph, Node *self );
	// the radius is the one of the blur, the others those of the shader
	virtual bool set_float( const std::string &key, float value );

private:
	BlurEffect *blur;
	MyRainOnGlassCore *core;
};



class GLRainOnGlass : public GLFilter
{
	Q_OBJECT
public:
	GLRainOnGlass( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	Parameter *amount, *dropsize, *speed, *fallspeed, *runs, *fog, *refraction, *trails, *droplets, *tint;
};

#endif // GLRAINONGLASS_H
