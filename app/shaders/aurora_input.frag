// Northern lights over a lake: curtains of light, stars, mountains and the reflection of it all.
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

// the sky above the horizon: x across, y up from the horizon
vec3 PREFIX(sky)( vec2 p, float t ) {
	vec3 col = mix( vec3( 0.01, 0.02, 0.05 ), vec3( 0.0, 0.01, 0.02 ), clamp( p.y * 1.5, 0.0, 1.0 ) );
	col += vec3( 0.02, 0.05, 0.07 ) * exp( -p.y * 6.0 );
	// stars
	vec2 g = p * vec2( 140.0, 140.0 );
	vec2 id = floor( g );
	float h = PREFIX(hash)( id );
	float star = step( 0.985, h ) * smoothstep( 0.5, 0.0, length( fract( g ) - 0.5 ) );
	star *= 0.6 + 0.4 * sin( t * ( 1.0 + 3.0 * h ) + h * 40.0 );
	col += vec3( 0.8, 0.9, 1.0 ) * star * smoothstep( 0.0, 0.25, p.y );
	// the curtains: vertical streaks along a wavy band
	float band = 0.0;
	vec3 glow = vec3( 0.0 );
	for ( int k = 0; k < 3; ++k ) {
		float fk = float( k );
		float wave = PREFIX(fbm)( vec2( p.x * 1.3 + fk * 7.0 + t * 0.04, fk * 3.0 + t * 0.05 ) );
		float base = 0.12 + 0.20 * wave + 0.06 * fk;
		float streak = PREFIX(noise)( vec2( p.x * 24.0 + wave * 12.0 + fk * 5.0, t * 0.25 + fk ) );
		streak = pow( streak, 1.6 );
		float up = p.y - base;
		float shape = smoothstep( -0.01, 0.03, up ) * exp( -up * ( 4.0 + 1.5 * fk ) );
		float amount = shape * streak * ( 1.6 - 0.35 * fk );
		float h2 = clamp( up * 2.5, 0.0, 1.0 );
		vec3 c = mix( vec3( 0.10, 1.00, 0.45 ), vec3( 0.55, 0.20, 0.95 ), h2 );
		c = mix( c, vec3( 1.0, 0.25, 0.55 ), smoothstep( 0.7, 1.0, h2 ) * 0.6 );
		glow += c * amount;
	}
	return col + glow;
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	float horizon = -0.22;
	vec3 col;
	// the mountains, a black line at the horizon, and the lake which mirrors the sky
	float ridge = horizon + 0.06 * PREFIX(fbm)( vec2( uv.x * 2.2 + 3.0, 0.0 ) ) + 0.02 * PREFIX(noise)( vec2( uv.x * 14.0, 1.0 ) );
	if ( uv.y > ridge ) {
		col = PREFIX(sky)( vec2( uv.x, uv.y - horizon ), t );
	}
	else if ( uv.y > horizon - 0.02 ) {
		col = vec3( 0.0, 0.004, 0.008 );
	}
	else {
		vec2 m = vec2( uv.x, horizon - uv.y + horizon );
		// the water moves the picture
		m.x += 0.006 * sin( uv.y * 90.0 + t * 1.5 ) * ( 0.3 + ( horizon - uv.y ) * 3.0 );
		col = PREFIX(sky)( vec2( m.x, m.y - horizon ), t ) * 0.55 + vec3( 0.0, 0.01, 0.015 );
	}
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
