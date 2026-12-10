// A thin film of oil on dark water: the colors of the interferences, which flow, with the shine of the liquid.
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
	for ( int i = 0; i < 4; ++i ) {
		v += a * PREFIX(noise)( p );
		p = p * 2.03 + vec2( 17.1, 9.3 );
		a *= 0.5;
	}
	return v;
}

// the thickness of the film, which the flow stretches into long swirls
float PREFIX(thickness)( vec2 p, float t ) {
	vec2 q = p * 0.9 + vec2( t * 0.020, -t * 0.014 );
	q += 1.2 * vec2( PREFIX(fbm)( q + vec2( 0.0, 3.1 ) + t * 0.01 ), PREFIX(fbm)( q + vec2( 5.2, 1.3 ) - t * 0.012 ) );
	return PREFIX(fbm)( q * 1.1 );
}

// the colors of the interferences of a thickness: each color goes through its own period
vec3 PREFIX(film)( float d ) {
	return 0.5 + 0.5 * cos( 6.2831 * ( d * vec3( 1.00, 1.09, 1.21 ) + vec3( 0.00, 0.20, 0.50 ) ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	vec2 p = uv * 1.0;
	float th = PREFIX(thickness)( p, t );
	float e = 0.02;
	float tx = PREFIX(thickness)( p + vec2( e, 0.0 ), t ) - th;
	float ty = PREFIX(thickness)( p + vec2( 0.0, e ), t ) - th;
	// the slope of the film, for the light
	vec3 n = normalize( vec3( -tx * 3.0, -ty * 3.0, e ) );

	// the water: dark, with the sky in it
	vec3 col = mix( vec3( 0.006, 0.010, 0.020 ), vec3( 0.025, 0.035, 0.060 ), smoothstep( -0.5, 0.6, uv.y + 0.3 * n.x ) );
	// the oil: it covers where the film is thick enough, and its colors follow the thickness
	float cover = smoothstep( 0.40, 0.82, PREFIX(fbm)( p * 0.7 + vec2( 3.0, t * 0.01 ) ) + 0.55 * th );
	vec3 film = PREFIX(film)( th * 1.9 + 0.25 * n.x + 0.1 * n.y );
	// the colors of the film are pale, pearly, never the pure ones of the screen
	film = mix( vec3( dot( film, vec3( 0.33 ) ) ), film, 0.55 );
	film = 0.25 + 0.85 * film;
	// brighter where it faces the light
	float lum = 0.30 + 0.85 * pow( clamp( 0.55 + 0.8 * n.y + 0.4 * n.x, 0.0, 1.0 ), 1.5 );
	col = mix( col, film * lum * 0.85, cover * 0.92 );
	// the shine of the liquid
	vec3 L = normalize( vec3( -0.5, 0.6, 0.65 ) );
	vec3 H = normalize( L + vec3( 0.0, 0.0, 1.0 ) );
	col += vec3( 1.0, 0.97, 0.92 ) * pow( max( dot( n, H ), 0.0 ), 70.0 ) * 0.7;
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
