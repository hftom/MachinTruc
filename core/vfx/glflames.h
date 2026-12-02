#ifndef GLFLAMES_H
#define GLFLAMES_H

#include <movit/blur_effect.h>
#include <movit/effect.h>
#include <movit/effect_chain.h>
#include <movit/effect_util.h>

#include "vfx/glfilter.h"



class FlamesShaderEffect : public Effect {
public:
	FlamesShaderEffect() : time(0), height(0.12f), intensity(1.0f), turbulence(1), bottom(0), aspect(16.0f / 9.0f) {
		register_float( "time", &time );
		register_float( "height", &height );
		register_float( "intensity", &intensity );
		register_float( "turbulence", &turbulence );
		register_float( "bottom", &bottom );
		register_float( "aspect", &aspect );
	}

	virtual std::string effect_type_id() const { return "FlamesShaderEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("flames.frag"); }

	// the image and its blurred copy
	virtual unsigned num_inputs() const { return 2; }

	// the inputs are many times per pixel
	virtual bool needs_texture_bounce() const { return true; }

	virtual void inform_input_size(unsigned input_num, unsigned width, unsigned height_) {
		if ( input_num == 0 )
			aspect = (float)width / (float)height_;
	}

private:
	float time, height, intensity, turbulence, bottom, aspect;
};



// input -> blur -> flames, the flames also reading the sharp input
class FlamesEffect : public Effect {
public:
	FlamesEffect() : blur( new movit::BlurEffect ), flames( new FlamesShaderEffect ) {}

	virtual std::string effect_type_id() const { return "FlamesEffect"; }
	std::string output_fragment_shader() { assert(false); }

	virtual void rewrite_graph( EffectChain *graph, Node *self ) {
		assert( self->incoming_links.size() == 1 );
		Node *input = self->incoming_links[0];

		Node *blur_node = graph->add_node( blur );
		Node *flames_node = graph->add_node( flames );
		graph->replace_receiver( self, flames_node );
		graph->connect_nodes( input, blur_node );
		graph->connect_nodes( blur_node, flames_node );
		graph->replace_sender( self, flames_node );

		self->disabled = true;
	}

	// "radius" is the blur radius in pixels, everything else goes to the shader
	virtual bool set_float( const std::string &key, float value ) {
		if ( key == "radius" )
			return blur->set_float( key, value );
		return flames->set_float( key, value );
	}

private:
	movit::BlurEffect *blur;
	FlamesShaderEffect *flames;
};



class GLFlames : public GLFilter
{
	Q_OBJECT
public:
	GLFlames( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	Parameter *height, *intensity, *turbulence, *speed, *fromBottom;
};

#endif //GLFLAMES_H
