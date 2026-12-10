// Beams of light from a window out of the picture, through the dust of a dark room.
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
	for ( int i = 0; i < 3; ++i ) {
		v += a * PREFIX(noise)( p );
		p = p * 2.03 + vec2( 17.1, 9.3 );
		a *= 0.5;
	}
	return v;
}

// the particles of one depth, drifting: lit where the beams are
float PREFIX(dust)( vec2 uv, float scale, float seed, vec2 drift, float t ) {
	vec2 g = uv * scale + drift * t + seed;
	vec2 id = floor( g );
	float h = PREFIX(hash)( id );
	if ( h > 0.30 )
		return 0.0;
	vec2 at = 0.3 + 0.4 * vec2( PREFIX(hash)( id + vec2( 3.1, 7.7 ) ), PREFIX(hash)( id + vec2( 9.3, 1.9 ) ) );
	float d = length( fract( g ) - at );
	// a particle turning catches the light, or not
	float turn = 0.25 + 0.75 * pow( 0.5 + 0.5 * sin( t * ( 0.5 + 2.0 * h ) + h * 80.0 ), 3.0 );
	return exp( -d * d / ( 0.0035 + 0.004 * h ) ) * turn * ( 0.4 + 0.6 * PREFIX(hash)( id + vec2( 5.5, 2.2 ) ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	// the window is far, up and to the left; the beams go to the lower right
	vec2 source = vec2( -1.9, 1.5 );
	vec2 v = uv - source;
	float dist = length( v );
	float angle = atan( v.y, v.x );
	float axis = atan( -1.0, 1.15 );
	float away = angle - axis;

	// the panes and the bars of the window cut the light in shafts of different widths
	float shafts = 0.55 * PREFIX(noise)( vec2( away * 34.0, t * 0.06 ) ) + 0.45 * PREFIX(noise)( vec2( away * 90.0 + 4.0, t * 0.11 ) );
	shafts = smoothstep( 0.30, 0.85, shafts );
	float window = smoothstep( 0.60, 0.15, abs( away + 0.02 ) );
	// the smoke in the air thickens the beams here and there
	float haze = 0.6 + 1.0 * PREFIX(fbm)( uv * 1.6 + vec2( t * 0.012, -t * 0.008 ) );
	float beam = shafts * window * haze * exp( -dist * 0.32 );

	// the room: a deep blue gray, a little lighter in the beams and near the window
	vec3 col = mix( vec3( 0.020, 0.028, 0.040 ), vec3( 0.006, 0.010, 0.016 ), smoothstep( -0.5, 0.6, uv.y - 0.4 * uv.x ) );
	col += vec3( 1.0, 0.84, 0.58 ) * beam * 0.95;
	col += vec3( 1.0, 0.85, 0.60 ) * 0.10 * window * exp( -dist * 0.9 );

	// the dust: three depths, and what is in the beam shines
	float particles = PREFIX(dust)( uv, 22.0, 3.0, vec2( 0.010, -0.018 ), t )
		+ 0.8 * PREFIX(dust)( uv, 40.0, 11.0, vec2( 0.006, -0.010 ), t )
		+ 0.6 * PREFIX(dust)( uv, 70.0, 23.0, vec2( 0.004, -0.006 ), t );
	col += vec3( 1.0, 0.88, 0.68 ) * particles * ( 0.05 + 2.4 * beam );
	col *= 1.0 - 0.3 * smoothstep( 0.5, 1.3, length( uv ) );
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
