// the part of the input holding the picture, stretched over the whole output
vec4 FUNCNAME( vec2 tc ) {
	return vec4(INPUT(PREFIX(offset) + tc * PREFIX(scale)).rgb, 1.0);
}
