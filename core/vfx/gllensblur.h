#ifndef GLLENSBLUR_H
#define GLLENSBLUR_H

#include <vector>

#include <movit/fft_convolution_effect.h>
#include <movit/resize_effect.h>

#include "vfx/glmask.h"
#include "vfx/virtualsizeeffect.h"



// highlights boost of LensBlurEffect, and its reverse
class LensExpandEffect : public Effect
{
public:
	LensExpandEffect( bool inverse ) : amount( 0 ), reverse( inverse ) { register_float( "amount", &amount ); }
	std::string effect_type_id() const { return "LensExpandEffect"; }
	std::string output_fragment_shader();

private:
	float amount;
	bool reverse;
};



// an output of another size than the input, which is not scaled
class LensMarginEffect : public Effect
{
public:
	// the output pixel p shows the input pixel p + shift, from the bottom left
	LensMarginEffect( int outputWidth, int outputHeight, int shiftX, int shiftY );
	std::string effect_type_id() const { return "LensMarginEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("lens_margin.frag"); }
	bool needs_texture_bounce() const { return true; }
	bool changes_output_size() const { return true; }
	bool one_to_one_sampling() const { return false; }
	void get_output_size( unsigned *width, unsigned *height, unsigned *virtualWidth, unsigned *virtualHeight ) const;
	void inform_input_size( unsigned, unsigned width, unsigned height );

private:
	int width, height, shiftX, shiftY;
	float scale[2], offset[2], first[2], last[2];
};



// The blur of a lens out of focus: every point becomes the shape of the
// aperture. Replaced by its passes when the chain is finalized.
// Settings: "amount" of the highlights boost, then "radius" in pixels,
// "blades" (0 for a disc), "angle" in radians, and "update".
class LensBlurEffect : public Effect
{
public:
	// radius up to maxRadius pixels on an image of this size; the convolution is made on a picture
	// "reduction" times smaller if more than 1
	LensBlurEffect( int width, int height, int maxRadius, int reduction = 1 );
	std::string effect_type_id() const { return "LensBlurEffect"; }
	std::string output_fragment_shader() { assert(false); return ""; }
	void rewrite_graph( EffectChain *graph, Node *self );
	bool set_float( const std::string &key, float value );

	// how far the corners of the aperture are, for a radius of 1
	static double reachOfCorners( int blades );

	// weights of a disc, or of a polygon, of a radius not necessarily whole,
	// in a square of 2*size+1 pixels
	static std::vector<float> aperture( int size, float radius, int blades, float angle );

private:
	void updateKernel();

	int kernelRadius, reduction;
	float radius, blades, angle;
	float drawnRadius, drawnBlades, drawnAngle;
	std::vector<float> kernel;  // used by the convolution as long as it lives

	// owned by the chain once it is rewritten
	LensExpandEffect *expand, *compress;
	LensMarginEffect *grow, *crop;
	movit::ResizeEffect *down;
	VirtualSizeEffect *up;
	FFTConvolutionEffect *convolution;
	bool inChain;

public:
	~LensBlurEffect();
};



class GLLensBlur : public GLMask
{
	Q_OBJECT
public:
	GLLensBlur( QString id, QString name );

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	QString getDescriptor( double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();

private:
	// the size of the square the apertures are drawn in
	int kernelRadius();
	// the radius in pixels, for the picture of this width
	double radiusInPixels( double pts );
	// how many times smaller than the picture the convolution is made
	int reduction( double pts );

	Parameter *amount, *blades, *angle, *highlights;
	int width, height, factor;
};

#endif //GLLENSBLUR_H
