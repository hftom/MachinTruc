#ifndef GLCHECKER_H
#define GLCHECKER_H

#include <movit/effect_util.h>

#include "vfx/glfilter.h"



class CheckerEffect : public Effect {
public:
	CheckerEffect() {}
	
	std::string effect_type_id() const { return "CheckerEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("checker.frag"); }
	bool needs_srgb_primaries() const { return false; }
	AlphaHandling alpha_handling() const { return INPUT_PREMULTIPLIED_ALPHA_KEEP_BLANK; }
};



// A checkerboard behind what is transparent, for pictures of 16/9: the
// background of the demonstrations of the effects, instead of black.
class GLChecker : public GLFilter
{
public:
	GLChecker( QString id = "GLChecker", QString name = "Checker" );
	QList<Effect*> getMovitEffects();
};

#endif //GLCHECKER_H
