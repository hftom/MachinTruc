// Inks which flow in the water: a noise folded on itself, in the colors of marbled paper.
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
		p = p * 2.0 + vec2( 11.3, 5.1 );
		a *= 0.5;
	}
	return v;
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 ) * 1.4;
	float t = PREFIX(time);
	// the noise is folded twice on itself: long soft flows
	vec2 q = vec2( PREFIX(fbm)( uv + t * 0.02 ), PREFIX(fbm)( uv + vec2( 5.2, 1.3 ) - t * 0.015 ) );
	vec2 r = vec2( PREFIX(fbm)( uv + 3.0 * q + vec2( 1.7, 9.2 ) + 0.08 * t ), PREFIX(fbm)( uv + 3.0 * q + vec2( 8.3, 2.8 ) + 0.07 * t ) );
	float f = PREFIX(fbm)( uv + 3.0 * r );
	// the ink: deep blue, paper, coral, and a green of water
	vec3 ink1 = vec3( 0.06, 0.12, 0.32 ), paper = vec3( 0.96, 0.92, 0.82 ), coral = vec3( 0.86, 0.34, 0.24 ), sea = vec3( 0.10, 0.52, 0.55 );
	vec3 col = mix( ink1, paper, smoothstep( 0.25, 0.75, f ) );
	col = mix( col, coral, smoothstep( 0.35, 0.95, r.x ) * 0.8 );
	col = mix( col, sea, smoothstep( 0.45, 1.0, q.y ) * 0.7 );
	// the lines of the comb, which follow the flow, thin and light
	float comb = abs( fract( f * 9.0 ) - 0.5 );
	col = mix( col, vec3( 0.99, 0.97, 0.92 ), smoothstep( 0.04, 0.0, abs( comb - 0.5 ) ) * 0.55 );
	col *= 0.92 + 0.08 * ( f - 0.5 );
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
