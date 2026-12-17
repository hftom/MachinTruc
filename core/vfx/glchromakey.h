#ifndef GLCHROMAKEY_H
#define GLCHROMAKEY_H

#include <movit/blur_effect.h>
#include <movit/effect.h>
#include <movit/effect_chain.h>
#include <movit/effect_util.h>
#include <movit/resize_effect.h>

#include "vfx/glfilter.h"



// uniforms shared by the shaders of the keyer
class KeyShaderEffect : public Effect {
public:
	KeyShaderEffect();

	virtual bool needs_texture_bounce() const { return true; }
	virtual void inform_input_size( unsigned input_num, unsigned width, unsigned height );
	virtual void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num );

protected:
	RGBTriplet keyColor;
	float blue, balance;
	float width, height;
};



class KeyScreenEffect : public KeyShaderEffect {
public:
	virtual std::string effect_type_id() const { return "KeyScreenEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("key_screen.frag"); }
};



class KeyMatteEffect : public KeyShaderEffect {
public:
	KeyMatteEffect();
	virtual std::string effect_type_id() const { return "KeyMatteEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("key_matte.frag"); }
	virtual unsigned num_inputs() const { return 2; }

private:
	float gain, clipBlack, clipWhite, smoothing;
};



class KeyCoreEffect : public KeyShaderEffect {
public:
	virtual std::string effect_type_id() const { return "KeyCoreEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("key_core.frag"); }
};



class KeyFinalEffect : public KeyShaderEffect {
public:
	KeyFinalEffect();
	virtual std::string effect_type_id() const { return "KeyFinalEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("key_final.frag"); }
	virtual unsigned num_inputs() const { return 6; }

private:
	float shrink, soften, spill, showMatte, fill, edgeColor;
};



class KeySolidEffect : public KeyShaderEffect {
public:
	virtual std::string effect_type_id() const { return "KeySolidEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("key_solid.frag"); }
	virtual unsigned num_inputs() const { return 2; }
};



class KeyRefineEffect : public KeyShaderEffect {
public:
	KeyRefineEffect();
	virtual std::string effect_type_id() const { return "KeyRefineEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("key_refine.frag"); }
	virtual unsigned num_inputs() const { return 4; }

private:
	float clipBlack, clipWhite;
};



class KeyDetailEffect : public KeyShaderEffect {
public:
	virtual std::string effect_type_id() const { return "KeyDetailEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("key_detail.frag"); }
	virtual unsigned num_inputs() const { return 2; }
};



// Gives a picture the size of the full one to what reads it, while it stays small: the bilinear filtering of the
// texture does the enlarging for free, when the next pass reads it
class VirtualSizeEffect : public Effect {
public:
	VirtualSizeEffect( unsigned w, unsigned h ) : vw( w ), vh( h ), iw( w ), ih( h ) {}
	virtual std::string effect_type_id() const { return "VirtualSizeEffect"; }
	std::string output_fragment_shader() { return "vec4 FUNCNAME(vec2 tc) { return INPUT(tc); }\n"; }
	virtual bool changes_output_size() const { return true; }
	virtual bool sets_virtual_output_size() const { return true; }
	virtual void inform_input_size( unsigned, unsigned w, unsigned h ) { iw = w; ih = h; }
	virtual void get_output_size( unsigned *w, unsigned *h, unsigned *virtualW, unsigned *virtualH ) const {
		*w = iw; *h = ih; *virtualW = vw; *virtualH = vh;
	}
private:
	unsigned vw, vh, iw, ih;
};



// Graph: screen color estimate -> color difference matte -> foreground color
// estimate -> refined matte -> details from luma -> core, edges and color
class ChromaKeyEffect : public Effect {
public:
	// The blur of the shrink of the edges costs two passes over the whole picture: it is left out of the graph
	// when the edges are not shrunk, since nothing reads it then.
	// The screen, the matte and the foreground color are low frequencies: they are made at half the size of the picture
	// (width and height), which is twice as fast, then read at the size of the picture.
	ChromaKeyEffect( bool withShrink, int width, int height );

	virtual std::string effect_type_id() const { return "ChromaKeyEffect"; }
	std::string output_fragment_shader() { assert(false); }
	virtual void rewrite_graph( EffectChain *graph, Node *self );

	// "screen_radius", "solid_radius", "core_radius" and "shrink_radius" are the blur radii in pixels,
	// other parameters are dispatched to the shaders that use them
	virtual bool set_float( const std::string &key, float value );
	virtual bool set_vec3( const std::string &key, const float *values );

private:
	movit::BlurEffect *screenBlur, *erodeBlur, *solidBlur, *coreBlur, *shrinkBlur;
	bool withShrink;
	movit::ResizeEffect *down;
	VirtualSizeEffect *upMatte, *upScreen, *upSolid;
	KeyScreenEffect *screen;
	KeyMatteEffect *matte;
	KeySolidEffect *solid;
	KeyRefineEffect *refine;
	KeyDetailEffect *detail;
	KeyCoreEffect *core;
	KeyFinalEffect *finalPass;
};



class GLChromaKey : public GLFilter
{
	Q_OBJECT
public:
	GLChromaKey( QString id, QString name );

	// the graph is not the same whether the edges are shrunk or not, nor for another size of picture: the chain is made again when it changes
	QString getDescriptor( double pts, Frame *src, Profile *p );
	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	// with the blur of the shrink, unless told otherwise by the descriptor
	bool shrinking;
	int width, height;
	Parameter *color, *gain, *balance, *clipBlack, *clipWhite, *smoothing;
	Parameter *shrink, *soften, *spill, *showMatte, *fill, *edgeColor;
};

#endif //GLCHROMAKEY_H
