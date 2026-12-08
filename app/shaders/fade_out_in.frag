// the picture goes to the color, which is opaque: what is under it is not seen
vec4 FUNCNAME( vec2 tc ) {
	vec4 c = PREFIX(show_second) > 0.0 ? INPUT2( tc ) : INPUT1( tc );
	return c * PREFIX(opacity) + vec4( PREFIX(color), 1.0 ) * (1.0 - PREFIX(opacity));
}
