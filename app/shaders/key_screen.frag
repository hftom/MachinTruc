// First pass of the chroma key: keep the pixels that surely belong to the screen,
// as (color * weight, weight). Once blurred, rgb / a is the local screen color.


float PREFIX(purity)( vec3 c ) {
	if ( PREFIX(blue) > 0.5 )
		c = c.rbg;
	float ref = mix( 0.5 * (c.r + c.b), max( c.r, c.b ), PREFIX(balance) );
	return (c.g - ref) / max( c.g, 0.0001 );
}

vec4 FUNCNAME( vec2 tc ) {
	vec4 src = INPUT( tc );
	if ( src.a <= 0.0 )
		return vec4( 0.0 );
	vec3 c = src.rgb / src.a;
	float key = max( PREFIX(purity)( PREFIX(key_color) ), 0.05 );
	float w = smoothstep( 0.45, 0.75, PREFIX(purity)( c ) / key );
	// too dark to tell
	float level = PREFIX(blue) > 0.5 ? c.b / max( PREFIX(key_color).b, 0.0001 ) : c.g / max( PREFIX(key_color).g, 0.0001 );
	w *= smoothstep( 0.05, 0.2, level ) * src.a;
	return vec4( c * w, w );
}
