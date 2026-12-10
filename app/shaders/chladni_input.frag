// The sand of a plate which vibrates: the lines where it does not move, in the figures which change.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	vec2 q = uv * 2.0;
	// two modes whose orders go from one figure to another
	float n = 3.0 + 2.2 * sin( t * 0.11 ) + 1.2 * sin( t * 0.27 + 1.0 );
	float m = 5.0 + 2.4 * sin( t * 0.09 + 2.0 ) + 1.0 * sin( t * 0.23 );
	const float PI = 3.14159265;
	float f = cos( n * PI * q.x ) * cos( m * PI * q.y ) - cos( m * PI * q.x ) * cos( n * PI * q.y );
	// a third, which gives the figure a little disorder
	f += 0.35 * cos( ( n + 2.0 ) * PI * q.x + t * 0.3 ) * cos( ( m - 1.0 ) * PI * q.y );
	float line = exp( -abs( f ) * 14.0 );
	float halo = exp( -abs( f ) * 3.0 );
	vec3 col = vec3( 0.02, 0.025, 0.04 ) + vec3( 0.04, 0.06, 0.10 ) * ( 0.5 + 0.5 * sign( f ) ) * halo;
	col += vec3( 1.0, 0.82, 0.45 ) * line * 1.25;
	col += vec3( 0.2, 0.5, 1.0 ) * halo * 0.25;
	// a vignette
	col *= 1.0 - 0.5 * dot( uv, uv );
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
