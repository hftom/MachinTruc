#ifndef VIRTUALSIZEEFFECT_H
#define VIRTUALSIZEEFFECT_H

#include <string>

#include <movit/effect.h>



// Gives a picture the size of the full one to what reads it, while it stays small: the bilinear filtering of the
// texture does the enlarging for free, when the next pass reads it
class VirtualSizeEffect : public movit::Effect {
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



#endif //VIRTUALSIZEEFFECT_H
