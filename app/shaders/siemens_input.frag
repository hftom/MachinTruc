// A star of Siemens: spokes which get closer at the center, to judge a sharpness and what an effect does to it.
vec3 PREFIX(lin)( vec3 c ) {
	return mix( c / 12.92, pow( ( c + 0.055 ) / 1.055, vec3( 2.4 ) ), step( 0.04045, c ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	float r = length( uv );
	float a = atan( uv.y, uv.x ) - t * 0.25;
	float spokes = 48.0;
	// a pixel in the unit of the angle
	float aa = 1.0 / ( max( r, 0.002 ) * PREFIX(iheight) ) * 0.5;
	float v = 0.5 + 0.5 * clamp( sin( spokes * a ) / max( spokes * aa * 0.5, 0.001 ), -1.0, 1.0 );
	// the center is gray where the spokes can not be told apart
	v = mix( 0.5, v, smoothstep( 0.0, 0.5, ( 1.0 / aa ) / ( spokes * 3.14159 ) ) );
	// the disc is limited, with a ring and the frame
	float disc = smoothstep( 0.46, 0.455, r );
	vec3 col = mix( vec3( 0.2 ), vec3( v ), disc );
	float ring = smoothstep( 0.003, 0.0, abs( r - 0.475 ) );
	col = mix( col, vec3( 0.85 ), ring );
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
