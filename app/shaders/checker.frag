vec4 FUNCNAME(vec2 tc) {
	vec4 top = INPUT(tc);
	// squares, the picture being 16/9; grays in linear light
	vec2 square = floor( tc * vec2( 32.0, 18.0 ) );
	float gray = mod( square.x + square.y, 2.0 ) < 0.5 ? 0.12 : 0.30;
	return top + (1.0 - top.a) * vec4( gray, gray, gray, 1.0 );
}
