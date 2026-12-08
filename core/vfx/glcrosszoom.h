#ifndef GLCROSSZOOM_H
#define GLCROSSZOOM_H

#include "vfx/glfilter.h"



class MyCrossZoomEffect : public Effect {
public:
	MyCrossZoomEffect() : position( 0 ), zoom( 0.6f ), blur( 0.5f ) {
		register_float( "position", &position );
		register_float( "zoom", &zoom );
		register_float( "blur", &blur );
	}

	virtual std::string effect_type_id() const { return "MyCrossZoomEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("cross_zoom.frag"); }
	// the inputs are read at other places than the one drawn
	virtual bool needs_texture_bounce() const { return true; }
	virtual bool needs_srgb_primaries() const { return false; }
	virtual unsigned num_inputs() const { return 2; }

private:
	float position, zoom, blur;
};



// The first picture goes toward the camera and fades, the second one comes from the same zoom and settles: as if we went through
// the first one into the second, with a motion blur along the radius.
class GLCrossZoom : public GLFilter
{
	Q_OBJECT
public:
	GLCrossZoom( QString id, QString name );

	bool process( const QList<Effect*>&, double pts, Frame *first, Frame *second, Profile *p );
	QList<Effect*> getMovitEffects();

protected:
	Parameter *position, *zoom, *blur;
};

#endif //GLCROSSZOOM_H
