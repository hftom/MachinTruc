#ifndef GLWIPE_H
#define GLWIPE_H

#include "vfx/glfilter.h"



class MyWipeEffect : public Effect {
public:
	MyWipeEffect() : shape( 0 ), invert( 0 ), position( 0 ), angle( 0 ), softness( 0.1f ), aspect( 1.777f ), count( 8 ) {
		register_int( "shape", &shape );
		register_float( "position", &position );
		register_float( "angle", &angle );
		register_float( "softness", &softness );
		register_float( "aspect", &aspect );
		register_int( "invert", &invert );
		register_float( "count", &count );
	}

	virtual std::string effect_type_id() const { return "MyWipeEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("wipe.frag"); }
	virtual bool needs_srgb_primaries() const { return false; }
	virtual unsigned num_inputs() const { return 2; }

private:
	int shape, invert;
	float position, angle, softness, aspect, count;
};



// The second picture appears behind an edge which crosses the first one: a straight line at any angle, a circle
// the hand of a clock, a growing rectangle or diamond, or blinds, with a sharp or a soft edge.
class GLWipe : public GLFilter
{
	Q_OBJECT
public:
	GLWipe( QString id, QString name );

	bool process( const QList<Effect*>&, double pts, Frame *first, Frame *second, Profile *p );
	QList<Effect*> getMovitEffects();

protected:
	Parameter *position, *shape, *angle, *softness, *invert, *count;
};

#endif //GLWIPE_H
