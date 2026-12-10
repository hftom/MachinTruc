// Tiles of arcs which turn one after the other, and draw a maze of neon.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

float PREFIX(hash)( vec2 p ) {
	p = fract( p * vec2( 123.34, 456.21 ) );
	p += dot( p, p + 45.32 );
	return fract( p.x * p.y );
}

vec4 FUNCNAME( vec2 tc ) {
	float tiles = 11.0;
	vec2 uv = tc * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 ) * tiles;
	float t = PREFIX(time);
	vec2 id = floor( uv );
	vec2 f = fract( uv );
	float h = PREFIX(hash)( id );
	// each tile has a time of its own to turn, by a quarter of a turn
	float period = 3.0 + 4.0 * PREFIX(hash)( id + 7.7 );
	float phase = t / period + h * 10.0;
	float turns = floor( phase );
	float ease = smoothstep( 0.0, 0.18, fract( phase ) );
	float angle = ( turns + ease ) * 1.5707963;
	if ( h > 0.5 ) angle = -angle;
	vec2 c = f - 0.5;
	c = mat2( cos( angle ), sin( angle ), -sin( angle ), cos( angle ) ) * c + 0.5;
	// the two arcs of the tile, around its two opposite corners
	float d1 = abs( length( c ) - 0.5 );
	float d2 = abs( length( c - 1.0 ) - 0.5 );
	float d = min( d1, d2 );
	float w = 0.075;
	float line = smoothstep( w + 0.012, w - 0.012, d );
	float glow = exp( -d * 16.0 );
	// the color follows the place and the time
	float hue = fract( ( id.x + id.y * 1.7 ) * 0.045 + t * 0.03 + h * 0.2 );
	vec3 col1 = 0.55 + 0.45 * cos( 6.2831853 * ( hue + vec3( 0.0, 0.33, 0.67 ) ) );
	vec3 col = vec3( 0.025, 0.03, 0.05 ) + col1 * glow * 0.22 + col1 * line * 1.0;
	col = mix( col, vec3( 1.0 ), line * smoothstep( 0.03, 0.0, d - w + 0.04 ) * 0.4 );
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
