// Color bars and ramps, with known values, to check the scopes and the colors of the work.
// The values are those which are shown (sRGB), whatever the pipeline does with them.
vec3 PREFIX(lin)( vec3 c ) {
	return mix( c / 12.92, pow( ( c + 0.055 ) / 1.055, vec3( 2.4 ) ), step( 0.04045, c ) );
}

vec3 PREFIX(bar)( float x, int row ) {
	int i = int( clamp( floor( x * 7.0 ), 0.0, 6.0 ) );
	float k = 0.75;
	if ( row == 0 ) {
		// white, yellow, cyan, green, magenta, red, blue at 75%
		if ( i == 0 ) return vec3( k, k, k );
		if ( i == 1 ) return vec3( k, k, 0.0 );
		if ( i == 2 ) return vec3( 0.0, k, k );
		if ( i == 3 ) return vec3( 0.0, k, 0.0 );
		if ( i == 4 ) return vec3( k, 0.0, k );
		if ( i == 5 ) return vec3( k, 0.0, 0.0 );
		return vec3( 0.0, 0.0, k );
	}
	// the reversed ones, with black between
	if ( i == 0 ) return vec3( 0.0, 0.0, k );
	if ( i == 1 ) return vec3( 0.0 );
	if ( i == 2 ) return vec3( k, 0.0, k );
	if ( i == 3 ) return vec3( 0.0 );
	if ( i == 4 ) return vec3( 0.0, k, k );
	if ( i == 5 ) return vec3( 0.0 );
	return vec3( k, k, k );
}

vec4 FUNCNAME( vec2 tc ) {
	float x = tc.x, y = tc.y;
	vec3 c;
	if ( y > 0.32 ) {
		c = PREFIX(bar)( x, 0 );
	}
	else if ( y > 0.27 ) {
		c = PREFIX(bar)( x, 1 );
	}
	else if ( y > 0.12 ) {
		// the dark part: a white, two chroma references, black, and the pluge (blacker than black, black, a little lighter)
		if ( x < 0.17 ) c = vec3( 0.0, 0.13, 0.30 );
		else if ( x < 0.34 ) c = vec3( 1.0 );
		else if ( x < 0.51 ) c = vec3( 0.20, 0.0, 0.42 );
		else if ( x < 0.68 ) c = vec3( 0.0 );
		else if ( x < 0.76 ) c = vec3( 0.0 );
		else if ( x < 0.84 ) c = vec3( 0.04 );
		else if ( x < 0.92 ) c = vec3( 0.0 );
		else c = vec3( 0.08 );
	}
	else if ( y > 0.06 ) {
		// a ramp of grays, smooth
		c = vec3( x );
	}
	else {
		// and one by steps, from black to white in eleven steps
		c = vec3( floor( x * 11.0 ) / 10.0 );
	}
	return vec4( PREFIX(lin)( clamp( c, 0.0, 1.0 ) ), 1.0 );
}
