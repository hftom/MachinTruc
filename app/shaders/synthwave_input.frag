// A sun with its slits, mountains and a grid of neon going toward the horizon.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

float PREFIX(hash)( float n ) { return fract( sin( n * 127.1 ) * 43758.5453 ); }

float PREFIX(ridge)( float x, float seed ) {
	// a broken line of peaks
	float i = floor( x ), f = fract( x );
	float a = PREFIX(hash)( i + seed ), b = PREFIX(hash)( i + 1.0 + seed );
	return mix( a, b, f * f * ( 3.0 - 2.0 * f ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	float horizon = -0.10;
	float px = 1.0 / PREFIX(iheight);
	vec3 col;

	// the sun, cut by slits which grow toward the bottom and rise
	vec2 sc = vec2( 0.0, horizon + 0.22 );
	float r = 0.27;
	float d = length( uv - sc );
	float k = clamp( ( sc.y + r - uv.y ) / ( 2.0 * r ), 0.0, 1.0 );

	if ( uv.y > horizon ) {
		float h = ( uv.y - horizon ) / ( 0.5 - horizon );
		// the sky: indigo over, violet, then a hot pink at the horizon
		col = mix( vec3( 0.95, 0.15, 0.50 ), vec3( 0.42, 0.06, 0.55 ), smoothstep( 0.0, 0.30, h ) );
		col = mix( col, vec3( 0.04, 0.01, 0.20 ), smoothstep( 0.20, 0.85, h ) );
		// some stars at the top
		vec2 g = uv * 70.0;
		float s = step( 0.985, PREFIX(hash)( floor( g.x ) * 17.0 + floor( g.y ) * 131.0 ) ) * smoothstep( 0.4, 0.0, length( fract( g ) - 0.5 ) );
		col += vec3( 1.0 ) * s * smoothstep( 0.4, 0.8, h ) * ( 0.7 + 0.3 * sin( t * 2.0 + floor( g.x ) ) );
		// the halo
		col += vec3( 1.0, 0.30, 0.55 ) * 0.55 * exp( -max( d - r, 0.0 ) * 6.0 );
		// the slits: thicker toward the bottom, rising slowly
		float band = fract( k * 9.0 - t * 0.3 );
		float cut = smoothstep( k * 0.8 - 0.03, k * 0.8 + 0.03, band );
		float sun = smoothstep( r + px, r - px, d ) * mix( 1.0, cut, smoothstep( 0.30, 0.38, k ) );
		vec3 sunCol = mix( vec3( 1.0, 0.95, 0.30 ), vec3( 1.0, 0.20, 0.55 ), smoothstep( 0.1, 0.9, k ) );
		col = mix( col, sunCol, sun );
		// the mountains, in front of the sun, with a neon rim
		float m = horizon + 0.012 + 0.07 * PREFIX(ridge)( uv.x * 4.0 + 2.0, 3.0 ) * smoothstep( 0.0, 0.5, abs( uv.x ) ) + 0.012 * PREFIX(ridge)( uv.x * 15.0, 9.0 );
		if ( uv.y < m ) col = mix( vec3( 0.16, 0.02, 0.28 ), vec3( 0.04, 0.0, 0.12 ), clamp( ( m - uv.y ) * 14.0, 0.0, 1.0 ) );
		col += vec3( 0.25, 0.85, 1.0 ) * smoothstep( 0.006, 0.0, abs( uv.y - m ) );
		col += vec3( 0.25, 0.85, 1.0 ) * 0.25 * exp( -abs( uv.y - m ) * 60.0 );
	}
	else {
		// the floor: a neon grid in perspective, which comes toward us
		float dy = horizon - uv.y;
		float z = 0.10 / dy;
		float x = uv.x * z * 6.0;
		float zz = z * 5.0 + t * 2.0;
		// the size of a pixel in the cells of the grid, so that the lines do not break far away
		float wx = px * z * 6.0;
		float wz = px * 5.0 * z * z / 0.10;
		float lx = abs( fract( x + 0.5 ) - 0.5 ), lz = abs( fract( zz + 0.5 ) - 0.5 );
		float ix = smoothstep( 1.5 * wx + 0.015, 0.0, lx ) * clamp( 0.5 / wx, 0.0, 1.0 );
		float iz = smoothstep( 1.5 * wz + 0.015, 0.0, lz ) * clamp( 0.5 / wz, 0.0, 1.0 );
		float glow = exp( -lx / ( wx * 4.0 + 0.05 ) ) * 0.25 * clamp( 0.5 / wx, 0.0, 1.0 ) + exp( -lz / ( wz * 4.0 + 0.05 ) ) * 0.25 * clamp( 0.5 / wz, 0.0, 1.0 );
		float grid = clamp( max( ix, iz ) + glow, 0.0, 1.0 );
		vec3 floorCol = mix( vec3( 0.35, 0.03, 0.40 ), vec3( 0.05, 0.0, 0.14 ), clamp( dy * 5.0, 0.0, 1.0 ) );
		vec3 line = mix( vec3( 1.0, 0.25, 0.85 ), vec3( 0.25, 0.85, 1.0 ), clamp( dy * 4.0 - 0.2, 0.0, 1.0 ) );
		col = floorCol + line * grid;
		// the sun is reflected on the floor, and the horizon is hazy
		col += vec3( 1.0, 0.30, 0.55 ) * 0.5 * exp( -dy * 9.0 ) * exp( -uv.x * uv.x * 4.0 );
		col += vec3( 1.0, 0.35, 0.6 ) * 0.35 * exp( -dy * 40.0 ) * smoothstep( 0.0, 0.004, dy );
	}
	return vec4( PREFIX(lin)( clamp( col, 0.0, 1.0 ) ), 1.0 );
}
