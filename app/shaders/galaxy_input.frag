// A spiral galaxy which turns slowly, in the dust and the stars.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

float PREFIX(hash)( vec2 p ) {
	p = fract( p * vec2( 233.34, 851.73 ) );
	p += dot( p, p + 23.45 );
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
		p = p * 2.1 + vec2( 3.7, 8.1 );
		a *= 0.5;
	}
	return v;
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	// the disc is seen a little from the side
	vec2 p = vec2( uv.x, uv.y * 1.35 );
	float r = length( p );
	float a = atan( p.y, p.x );
	float turn = t * 0.04 / ( 0.15 + r );
	// two arms, wound around the center
	float arms = 0.5 + 0.5 * cos( 2.0 * ( a + log( r + 0.02 ) * 3.2 - turn ) );
	float disc = exp( -r * 3.2 );
	float dust = PREFIX(fbm)( vec2( a * 2.0 + log( r + 0.02 ) * 3.0 - turn * 2.0, r * 9.0 ) );
	float density = ( pow( arms, 2.5 ) * 0.9 + 0.12 ) * disc * ( 0.45 + 1.1 * dust );
	vec3 arm = mix( vec3( 0.35, 0.55, 1.0 ), vec3( 0.95, 0.55, 0.85 ), clamp( dust * 1.6, 0.0, 1.0 ) );
	vec3 col = vec3( 0.003, 0.004, 0.012 ) + arm * density * 1.7;
	// the dark lanes of dust, and the yellow core
	col *= 1.0 - 0.45 * smoothstep( 0.55, 0.9, dust ) * pow( arms, 1.5 );
	col += vec3( 1.0, 0.78, 0.45 ) * exp( -r * r * 90.0 ) * 1.4;
	col += vec3( 1.0, 0.6, 0.3 ) * exp( -r * 14.0 ) * 0.25;
	// stars: in the arms, and far away
	vec2 g = uv * 190.0;
	vec2 id = floor( g );
	float h = PREFIX(hash)( id );
	float star = step( 0.9 + 0.08 * ( 1.0 - density * 4.0 ), h ) * smoothstep( 0.5, 0.0, length( fract( g ) - 0.5 ) );
	star *= 0.55 + 0.45 * sin( t * ( 0.8 + 2.0 * h ) + h * 60.0 );
	col += mix( vec3( 0.8, 0.9, 1.0 ), vec3( 1.0, 0.85, 0.6 ), fract( h * 7.0 ) ) * star;
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
