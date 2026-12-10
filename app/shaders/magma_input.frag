// Magma seen from above: plates of cooled crust drifting on the glowing lava, which shows in the cracks.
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

// the distance to the nearest point and to the second nearest: their difference is nothing at the border of a plate
vec2 PREFIX(voronoi)( vec2 p, float t ) {
	vec2 i = floor( p ), f = fract( p );
	float d1 = 8.0, d2 = 8.0;
	for ( int y = -1; y <= 1; ++y ) {
		for ( int x = -1; x <= 1; ++x ) {
			vec2 g = vec2( float( x ), float( y ) );
			vec2 h = vec2( PREFIX(hash)( i + g ), PREFIX(hash)( i + g + vec2( 17.3, 5.1 ) ) );
			// the plates slowly drift
			vec2 o = 0.5 + 0.42 * sin( t * 0.10 * ( 0.5 + h ) + 6.2831 * h.yx );
			float d = length( g + o - f );
			if ( d < d1 ) { d2 = d1; d1 = d; }
			else if ( d < d2 ) d2 = d;
		}
	}
	return vec2( d1, d2 );
}

// the colors of the lava, from the dark red of the cooling to the white of the heart
vec3 PREFIX(heat)( float h ) {
	vec3 c = mix( vec3( 0.30, 0.015, 0.0 ), vec3( 1.0, 0.26, 0.02 ), smoothstep( 0.0, 0.5, h ) );
	c = mix( c, vec3( 1.0, 0.72, 0.18 ), smoothstep( 0.5, 0.9, h ) );
	return mix( c, vec3( 1.0, 0.95, 0.70 ), smoothstep( 0.9, 1.5, h ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	vec2 p = uv * 3.6;
	// the cracks are not straight
	p += 0.35 * vec2( PREFIX(fbm)( p * 0.7 + t * 0.015 ) - 0.5, PREFIX(fbm)( p * 0.7 + 7.0 - t * 0.012 ) - 0.5 );

	vec2 v = PREFIX(voronoi)( p, t );
	float edge = v.y - v.x;
	// the cracks between the plates
	float crack = 1.0 - smoothstep( 0.0, 0.15, edge );
	// the lava is hotter here and there, and moves
	float hv = PREFIX(fbm)( p * 2.2 + vec2( 0.0, -t * 0.12 ) );
	hv = smoothstep( 0.25, 0.75, hv );
	float heat = crack * ( 0.10 + 1.25 * hv );
	// the crust: almost black, rough, a little red near the cracks
	float rough = PREFIX(fbm)( p * 7.0 );
	vec3 crust = vec3( 0.075, 0.058, 0.050 ) * ( 0.25 + 1.5 * rough * rough + 0.6 * PREFIX(noise)( p * 22.0 ) );
	// the plates are a little higher in their middle
	crust *= 0.7 + 0.9 * smoothstep( 0.0, 0.6, edge );
	float glow = exp( -edge * 4.5 ) * ( 0.25 + 1.0 * hv );
	crust += vec3( 0.65, 0.10, 0.0 ) * glow * 0.45 * ( 0.6 + 0.8 * rough );
	vec3 lava = PREFIX(heat)( heat ) * ( 0.9 + 0.9 * heat );
	vec3 col = mix( crust, lava, smoothstep( 0.05, 0.6, crack * ( 0.25 + hv ) ) );
	// the heat in the air
	col += vec3( 0.30, 0.05, 0.0 ) * 0.10 * ( 0.5 + 0.5 * hv ) * exp( -edge * 2.0 );
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
