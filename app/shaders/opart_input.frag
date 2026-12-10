// Lines which bend and pinch, in black and white: the vertigo of the op art.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	float lines = 34.0;
	// the waves are strong in the middle and fade toward the sides; the middle moves
	float cx = 0.25 * sin( t * 0.35 );
	float env = exp( -pow( ( uv.x - cx ) * 2.2, 2.0 ) );
	float wave = 0.06 * env * sin( uv.x * 11.0 + t * 0.9 ) + 0.03 * env * sin( uv.x * 27.0 - t * 1.3 );
	float y = ( uv.y + wave + 0.0 ) * lines;
	float u = fract( y );
	// a pixel in the unit of the lines
	float px = lines / PREFIX(iheight);
	float v = smoothstep( 0.5 - px, 0.5 + px, abs( u - 0.5 ) * 2.0 * 0.5 + 0.25 );
	float bw = smoothstep( 0.25 - px * 0.5, 0.25 + px * 0.5, abs( u - 0.5 ) );
	// the width of the black grows where the waves pinch
	float widen = 0.10 * env * sin( uv.x * 11.0 + t * 0.9 );
	bw = smoothstep( 0.25 + widen - px * 0.5, 0.25 + widen + px * 0.5, abs( u - 0.5 ) );
	vec3 col = mix( vec3( 0.04 ), vec3( 0.96 ), bw );
	return vec4( PREFIX(lin)( col ), 1.0 );
}
