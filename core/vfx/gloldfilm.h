#ifndef GLOLDFILM_H
#define GLOLDFILM_H

#include <movit/effect_util.h>

#include "vfx/glfilter.h"



// the look of an old film: grain, scratches, dust, flicker, the picture which jumps a little in
// its gate, a darker frame and the colors of the time
class MyOldFilmEffect : public Effect {
public:
	MyOldFilmEffect();
	std::string effect_type_id() const { return "MyOldFilmEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("old_film.frag"); }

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
	float time, grain, scratches, dust, flicker, jitter, vignette, sepia, desaturate, fps;
};



class GLOldFilm : public GLFilter
{
	Q_OBJECT
public:
	GLOldFilm( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	Parameter *grain, *scratches, *dust, *flicker, *jitter, *vignette, *sepia, *desaturate, *fps;
};

#endif // GLOLDFILM_H
