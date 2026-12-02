uniform sampler2D PREFIX(string_tex);
uniform sampler2D PREFIX(matte_tex);
uniform vec2 PREFIX(offset);
uniform vec2 PREFIX(scale);

vec4 FUNCNAME( vec2 tc ) {
	vec4 video = INPUT( tc );
	tc -= PREFIX(offset);
	tc *= PREFIX(scale);
	vec2 pos = vec2( tc.x, 1.0 - tc.y );
	// background and outline, premultiplied
	vec4 decoration = tex2D( PREFIX(string_tex), pos );
	// the video fills the glyphs, on top of the decoration
	vec4 fill = video * tex2D( PREFIX(matte_tex), pos ).a;
	return (fill + (1.0 - fill.a) * decoration) * PREFIX(opacity);
}
