// Ink released in water: dark clouds with long tendrils which unfold, over a pale background.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

float PREFIX(hash)( vec2 p ) {
	p = fract( p * vec2( 123.34, 456.21 ) );
	p += dot( p, p + 45.32 );
	return fract( p.x * p.y );
}

float PREFIX(noise)( vec2 p ) {
	vec2 i = floor( p ), f = fract( p );
	f = f * f * ( 3.0 - 2.0 * f );
	return mix( mix( PREFIX(hash)( i ), PREFIX(hash)( i + vec2( 1.0, 0.0 ) ), f.x ),
		mix( PREFIX(hash)( i + vec2( 0.0, 1.0 ) ), PREFIX(hash)( i + vec2( 1.0, 1.0 ) ), f.x ), f.y );
}

float PREFIX(fbm)( vec2 p ) {
	float v = 0.0, a = 0.5;
	for ( int i = 0; i < 5; ++i ) {
		v += a * PREFIX(noise)( p );
		p = p * 2.03 + vec2( 17.1, 9.3 );
		a *= 0.5;
	}
	return v;
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	vec2 p = uv * 1.5;
	// the flow folds the plane on itself twice: this is what makes the tendrils
	vec2 q = vec2( PREFIX(fbm)( p + vec2( 0.0, t * 0.030 ) ), PREFIX(fbm)( p + vec2( 5.2, 1.3 ) - t * 0.026 ) );
	vec2 r = vec2( PREFIX(fbm)( p + 2.6 * q + vec2( 1.7, 9.2 ) + t * 0.020 ), PREFIX(fbm)( p + 2.6 * q + vec2( 8.3, 2.8 ) - t * 0.017 ) );
	float f = PREFIX(fbm)( p + 3.2 * r );
	// the thick of the ink, and its fine edges where it is stretched
	float body = smoothstep( 0.34, 0.62, f );
	float tendril = 1.0 - abs( 2.0 * PREFIX(fbm)( p * 1.7 + 3.4 * r + 4.0 ) - 1.0 );
	tendril = pow( tendril, 3.0 );
	float ink = clamp( body * ( 0.80 + 0.5 * tendril ) + 0.45 * tendril * smoothstep( 0.15, 0.4, f ), 0.0, 1.0 );

	// the paper of the water, a little lighter in the middle
	vec3 water = mix( vec3( 0.90, 0.92, 0.92 ), vec3( 0.97, 0.97, 0.95 ), exp( -dot( uv, uv ) * 0.8 ) );
	// the ink is blue black, and bluer where it is thin
	vec3 dark = vec3( 0.025, 0.03, 0.07 );
	vec3 thin = vec3( 0.16, 0.26, 0.48 );
	vec3 inkColor = mix( thin, dark, smoothstep( 0.35, 0.95, ink ) );
	vec3 col = mix( water, inkColor, ink );
	// the edge of the ink takes the light
	col += vec3( 0.04, 0.05, 0.07 ) * smoothstep( 0.0, 0.25, ink ) * ( 1.0 - smoothstep( 0.25, 0.6, ink ) );
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
