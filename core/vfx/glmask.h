#ifndef GLMASK_H
#define GLMASK_H

#include "vfx/glfilter.h"
#include "engine/util.h"



// selection of a color
class MaskEffect : public Effect
{
public:
	MaskEffect();
	std::string effect_type_id() const;
	std::string output_fragment_shader();
	bool needs_texture_bounce() const { return true; }
	void inform_input_size( unsigned, unsigned width, unsigned height );
	void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num );

private:
	RGBTriplet keyColor;
	float tolerance, softness, lumaWeight;
	float width, height;
};



// selection of a shape
class ShapeMaskEffect : public Effect
{
public:
	ShapeMaskEffect();
	std::string effect_type_id() const;
	std::string output_fragment_shader();
	void inform_input_size( unsigned, unsigned width, unsigned height );
	void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num );

private:
	float centerX, centerY, shapeWidth, shapeHeight;
	float angle, rounding, feather, sar, rectangle;
	float width, height;
};



class MixMaskEffect : public Effect
{
public:
	MixMaskEffect();
	std::string effect_type_id() const;
	std::string output_fragment_shader();
	unsigned num_inputs() const { return 3; }

private:
	int invert, show;
	float bypass;
};



class PseudoEffect;



// Base of the effects which can be limited to a selection.
class GLMask : public GLFilter
{
	Q_OBJECT
public:
	enum SelectionMode{ NOSELECTION, COLORSELECTION, SHAPESELECTION };

	GLMask( QString id, QString name );

	void setParameters();
	void setGraph( EffectChain *graph, Node *input, Node *receiverSender, Node *effect, PseudoEffect *owner );

	QString getMaskDescriptor( double pts, Frame *src, Profile *p  );
	bool processMask( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	virtual void ovdUpdate( QString type, QVariant val );
	// while picking a color on the video, the effect is not applied
	void setPicking( bool b ) { picking = b; }

private:
	bool picking;
	QVariant ovdOffset, ovdScale, ovdStretch;

	Parameter *selectionMode, *invertColor, *showColor;
	Parameter *color, *tolerance, *softness, *lumaWeight, *smoothColor;
	Parameter *rectangle, *xOffset, *yOffset, *sizePercent;
	Parameter *shapeWidth, *shapeHeight, *shapeAngle, *shapeRound, *shapeSoft;
};



// Stands for the effect in the chain, and is replaced by the effect and the
// selection when the chain is finalized. A filter can be present several times
// in a chain, so the movit effects of a selection belong to this one.
class PseudoEffect : public Effect
{
public:
	PseudoEffect( GLMask *parent, Effect *effect ) : mask(NULL), mix(NULL), blur(NULL), mode(0), realEffect(effect), glMask(parent) {}
	std::string effect_type_id() const {return "PseudoEffect";}
	std::string output_fragment_shader() {assert(false);}

	void rewrite_graph(EffectChain *graph, Node *self) {
		Node *input = self->incoming_links[0];
		Node *real_node = graph->add_node(realEffect);
		glMask->setGraph(graph, input, self, real_node, this);

		self->disabled = true;
	}

	bool set_int(const std::string &key, int value) {
		return realEffect->set_int(key, value);
	}
	bool set_float(const std::string &key, float value) {
		return realEffect->set_float(key, value);
	}
	bool set_vec2(const std::string &key, const float *values) {
		return realEffect->set_vec2(key, values);
	}
	bool set_vec3(const std::string &key, const float *values) {
		return realEffect->set_vec3(key, values);
	}
	bool set_vec4(const std::string &key, const float *values) {
		return realEffect->set_vec4(key, values);
	}

	Effect *mask, *mix, *blur;
	int mode;

protected:
	Effect *realEffect;
	GLMask *glMask;
};

#endif // GLMASK_H
