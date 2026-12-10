// Out of focus lights drifting at several depths: discs with a brighter rim, warm and cold, over a dark background.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

float PREFIX(hash)( vec2 p ) {
	p = fract( p * vec2( 123.34, 456.21 ) );
	p += dot( p, p + 45.32 );
	return fract( p.x * p.y );
}

// the discs of one depth: the nearer, the larger and the faster
vec3 PREFIX(layer)( vec2 uv, float scale, float speed, float seed, float t, float density ) {
	vec2 p = uv * scale + vec2( t * speed * 0.35, t * speed );
	vec2 i = floor( p ), f = fract( p );
	vec3 sum = vec3( 0.0 );
	for ( int y = -1; y <= 1; ++y ) {
		for ( int x = -1; x <= 1; ++x ) {
			vec2 g = vec2( float( x ), float( y ) );
			vec2 id = i + g + seed;
			float h = PREFIX(hash)( id );
			if ( h < density ) {
				vec2 c = vec2( PREFIX(hash)( id + vec2( 1.7, 9.2 ) ), PREFIX(hash)( id + vec2( 8.3, 2.8 ) ) );
				float r = 0.17 + 0.24 * PREFIX(hash)( id + vec2( 4.1, 6.6 ) );
				float d = length( g + c - f );
				float inside = smoothstep( r, r * 0.9, d );
				// the rim of the lens is brighter
				float rim = 1.0 + 0.9 * smoothstep( r * 0.70, r * 0.95, d );
				float breathe = 0.55 + 0.45 * sin( t * ( 0.25 + 0.5 * h ) + h * 60.0 );
				float k = PREFIX(hash)( id + vec2( 3.3, 1.1 ) );
				// warm, rose or cold
				vec3 col = k < 0.45 ? mix( vec3( 1.0, 0.62, 0.28 ), vec3( 1.0, 0.86, 0.55 ), k * 2.2 )
					: ( k < 0.7 ? vec3( 1.0, 0.42, 0.55 ) : mix( vec3( 0.35, 0.65, 1.0 ), vec3( 0.55, 0.50, 1.0 ), ( k - 0.7 ) * 3.3 ) );
				sum += col * inside * rim * breathe * ( 0.22 + 0.45 * PREFIX(hash)( id + vec2( 6.0, 7.0 ) ) );
			}
		}
	}
	return sum;
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	// a dark room, a little lighter low and to the side
	vec3 col = mix( vec3( 0.050, 0.035, 0.090 ), vec3( 0.010, 0.030, 0.070 ), smoothstep( -0.5, 0.5, uv.y + 0.2 * uv.x ) );
	col += vec3( 0.08, 0.03, 0.05 ) * exp( -dot( uv - vec2( 0.5, -0.3 ), uv - vec2( 0.5, -0.3 ) ) * 3.0 );

	vec3 lights = PREFIX(layer)( uv, 2.6, 0.020, 10.0, t, 0.42 )
		+ PREFIX(layer)( uv, 4.6, 0.012, 20.0, t, 0.50 )
		+ PREFIX(layer)( uv, 8.0, 0.006, 30.0, t, 0.55 ) * 0.8;
	// the lights add up, and do not go beyond the white
	col += 1.0 - exp( -lights * 1.5 );
	// the edges are darker
	col *= 1.0 - 0.35 * smoothstep( 0.5, 1.2, length( uv * vec2( 0.8, 1.2 ) ) );
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
