// A zone plate of Fresnel: circles which get tighter toward the edge, up to the finest the picture can hold.
// What it shows of a resize or an effect is the moire where the picture is too fine for it.
vec3 PREFIX(lin)( vec3 c ) {
	return mix( c / 12.92, pow( ( c + 0.055 ) / 1.055, vec3( 2.4 ) ), step( 0.04045, c ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 px = ( tc - 0.5 ) * vec2( PREFIX(iwidth), PREFIX(iheight) );
	float t = PREFIX(time);
	// the frequency is half a cycle by pixel at the middle of the left and right edges
	float R = PREFIX(iwidth) * 0.5;
	float phase = 3.14159265 * dot( px, px ) / ( 2.0 * R );
	// the rings go outward
	float v = 0.5 + 0.5 * cos( phase - t * 2.0 );
	return vec4( PREFIX(lin)( vec3( v ) ), 1.0 );
}
