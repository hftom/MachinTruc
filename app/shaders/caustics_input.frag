// The lights which move at the bottom of a pool.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = tc * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time) * 0.5 + 23.0;
	const float TAU = 6.28318530718;
	vec2 p = mod( uv * TAU * 0.6, TAU ) - 250.0;
	vec2 i = p;
	float c = 1.0;
	float inten = 0.005;
	for ( int n = 0; n < 5; ++n ) {
		float tt = t * ( 1.0 - 3.5 / float( n + 1 ) );
		i = p + vec2( cos( tt - i.x ) + sin( tt + i.y ), sin( tt - i.y ) + cos( tt + i.x ) );
		c += 1.0 / length( vec2( p.x / ( sin( i.x + tt ) / inten ), p.y / ( cos( i.y + tt ) / inten ) ) );
	}
	c /= 5.0;
	c = 1.17 - pow( c, 1.4 );
	float lights = pow( abs( c ), 9.0 );
	vec3 water = mix( vec3( 0.0, 0.28, 0.42 ), vec3( 0.0, 0.5, 0.62 ), tc.y );
	vec3 col = water + vec3( 0.7, 0.95, 1.0 ) * lights;
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
