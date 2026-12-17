#ifndef GLHANDDRAWING_H
#define GLHANDDRAWING_H

#include <movit/effect.h>
#include <movit/effect_chain.h>
#include <movit/effect_util.h>
#include <movit/resize_effect.h>

#include "vfx/glfilter.h"
#include "vfx/virtualsizeeffect.h"



// One pass of the drawing. All of them read around the current pixel: they get
// textures, and the size of a pixel of a 720 lines picture, "step", so that the
// drawing does not depend on the resolution.
class HandDrawingPass : public Effect {
public:
	HandDrawingPass( QString shader, unsigned inputs ) : shader( shader ), inputs( inputs ), iwidth( 1 ), iheight( 1 ) {
		step[0] = step[1] = 1;
		register_uniform_vec2( "step", step );
	}
	std::string effect_type_id() const { return "HandDrawingPass"; }
	std::string output_fragment_shader() { return GLFilter::getShader( shader ); }
	unsigned num_inputs() const { return inputs; }
	bool needs_texture_bounce() const { return true; }
	AlphaHandling alpha_handling() const { return INPUT_AND_OUTPUT_PREMULTIPLIED_ALPHA; }

	void inform_input_size( unsigned input, unsigned width, unsigned height ) {
		if ( input == 0 ) {
			iwidth = width;
			iheight = height;
		}
	}

	void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num ) {
		Effect::set_gl_state( glsl_program_num, prefix, sampler_num );
		float unit = qMin( iwidth, iheight ) / 720.0f;
		step[0] = unit / iwidth;
		step[1] = unit / iheight;
	}

protected:
	// a uniform of this pass, set by name
	void addUniform( const char *key, float *value, float def ) {
		*value = def;
		register_float( key, value );
	}

private:
	QString shader;
	unsigned inputs;
	float iwidth, iheight;
	float step[2];
};



// turns the input into gamma encoded colors, a pixel at a time
class HandDrawingGamma : public Effect {
public:
	std::string effect_type_id() const { return "HandDrawingGamma"; }
	std::string output_fragment_shader() { return GLFilter::getShader( "hand_gamma.frag" ); }
	AlphaHandling alpha_handling() const { return INPUT_AND_OUTPUT_PREMULTIPLIED_ALPHA; }
};



// the blur of the tensor, whose step is a third of its sigma
class HandDrawingBlur : public HandDrawingPass {
public:
	HandDrawingBlur( bool vertical ) : HandDrawingPass( "hand_blur.frag", 1 ), vertical( vertical ) {}

	void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num ) {
		HandDrawingPass::set_gl_state( glsl_program_num, prefix, sampler_num );
		float s[2] = { vertical ? 0 : stepOf( 0 ), vertical ? stepOf( 1 ) : 0 };
		set_uniform_vec2( glsl_program_num, prefix, "direction", s );
	}

	void inform_input_size( unsigned input, unsigned width, unsigned height ) {
		HandDrawingPass::inform_input_size( input, width, height );
		w = width;
		h = height;
	}

private:
	float stepOf( int axis ) const { return qMin( w, h ) / 720.0f / (axis ? h : w); }

	bool vertical;
	float w, h;
};



class HandDrawingDog : public HandDrawingPass {
public:
	HandDrawingDog() : HandDrawingPass( "hand_dog.frag", 2 ) { addUniform( "width", &width, 1 ); }

private:
	float width;
};



class HandDrawingFlow : public HandDrawingPass {
public:
	HandDrawingFlow() : HandDrawingPass( "hand_flow.frag", 2 ) { addUniform( "detail", &detail, 1 ); }

private:
	float detail;
};



class HandDrawingSmooth : public HandDrawingPass {
public:
	HandDrawingSmooth( bool along ) : HandDrawingPass( "hand_smooth.frag", 2 ) { addUniform( "along", &this->along, along ); }

private:
	float along;
};



class HandDrawingDraw : public HandDrawingPass {
public:
	HandDrawingDraw() : HandDrawingPass( "hand_drawing.frag", 3 ) {
		addUniform( "lines", &lines, 1 );
		addUniform( "color", &color, 1 );
		addUniform( "paper", &paper, 1 );
	}

private:
	float lines, color, paper;
};



// the whole chain of passes, seen as one effect
class HandDrawingEffect : public Effect {
public:
	// The lines and the smoothing are made in pixels of a 720 lines picture: for a larger picture of this size
	// (width and height), they are made on a picture of 720 lines, which costs as many times less as the picture
	// has more pixels, and read back at full size.
	HandDrawingEffect( int width, int height );
	// the size of the picture the passes work on, for a picture of this size
	static void workSize( int width, int height, int *workWidth, int *workHeight );
	std::string effect_type_id() const { return "HandDrawingEffect"; }
	std::string output_fragment_shader() { assert(false); }
	void rewrite_graph( EffectChain *graph, Node *self );
	// "width" and "detail" are for the lines, everything else for the last pass
	bool set_float( const std::string &key, float value ) {
		if ( key == "width" )
			return dog->set_float( key, value );
		if ( key == "detail" )
			return flow->set_float( key, value );
		return draw->set_float( key, value );
	}

private:
	HandDrawingDog *dog;
	HandDrawingFlow *flow;
	HandDrawingDraw *draw;
	movit::ResizeEffect *down;
	VirtualSizeEffect *upSmooth, *upLines;
};



class GLHandDrawing : public GLFilter
{
	Q_OBJECT
public:
	GLHandDrawing( QString id, QString name );
	~GLHandDrawing();

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	// the passes are made for a size of picture
	QString getDescriptor( double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	int width, height;
	Parameter *detail, *lineWidth, *lines, *color, *paper;
};

#endif //GLHANDDRAWING_H
