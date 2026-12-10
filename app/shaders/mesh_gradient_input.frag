// Large soft blobs of color which drift and mix into each other, with a fine grain against the banding.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

float PREFIX(hash)( vec2 p ) {
	p = fract( p * vec2( 123.34, 456.21 ) );
	p += dot( p, p + 45.32 );
	return fract( p.x * p.y );
}

// the colors the blobs take, one after the other
vec3 PREFIX(palette)( float k ) {
	k = mod( k, 6.0 );
	if ( k < 1.0 ) return vec3( 0.10, 0.20, 0.85 );
	if ( k < 2.0 ) return vec3( 0.58, 0.20, 0.90 );
	if ( k < 3.0 ) return vec3( 0.98, 0.28, 0.52 );
	if ( k < 4.0 ) return vec3( 1.00, 0.60, 0.24 );
	if ( k < 5.0 ) return vec3( 0.08, 0.72, 0.80 );
	return vec3( 0.97, 0.90, 0.78 );
}

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	// the plane itself flows, so that the blobs are not round
	vec2 q = uv + 0.16 * vec2( sin( uv.y * 2.3 + t * 0.15 ), sin( uv.x * 2.1 - t * 0.12 ) );
	q += 0.08 * vec2( sin( q.y * 4.1 - t * 0.2 + 1.0 ), sin( q.x * 3.7 + t * 0.17 ) );

	vec3 sum = vec3( 0.0 );
	float weights = 0.0;
	// the colors change slowly: each blob goes to the next of the palette
	float shift = t * 0.02;
	for ( int i = 0; i < 6; ++i ) {
		float k = float( i );
		vec2 c = vec2( 0.85 * sin( t * 0.09 * ( 1.0 + 0.27 * k ) + k * 1.9 ), 0.48 * cos( t * 0.11 * ( 1.0 + 0.19 * k ) + k * 2.7 ) );
		float d2 = dot( q - c, q - c );
		float w = pow( d2 + 0.07, -1.7 );
		float s = smoothstep( 0.0, 1.0, fract( shift ) );
		vec3 col = mix( PREFIX(palette)( k + floor( shift ) ), PREFIX(palette)( k + floor( shift ) + 1.0 ), s );
		// mixed in linear light, which keeps the colors clear
		sum += PREFIX(lin)( col ) * w;
		weights += w;
	}
	vec3 col = sum / weights;
	// a little light and shade over it
	col *= 0.82 + 0.32 * smoothstep( -0.6, 0.6, q.y + 0.25 * sin( q.x * 1.6 + t * 0.1 ) );
	// the grain: pixels of two levels, never the same band
	col += ( PREFIX(hash)( floor( tc * vec2( PREFIX(iwidth), PREFIX(iheight) ) ) + fract( t ) * 31.0 ) - 0.5 ) * 0.006;
	return vec4( clamp( col, 0.0, 1.0 ), 1.0 );
}
