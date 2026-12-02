// Second pass of the chroma key: the matte, from the color difference between
// the primary of the screen and the two other channels (linear light).
// INPUT1 is the image, INPUT2 the blurred screen pixels.

uniform vec2 PREFIX(texel);

float PREFIX(difference)( vec3 c ) {
	if ( PREFIX(blue) > 0.5 )
		c = c.rbg;
	return c.g - mix( 0.5 * (c.r + c.b), max( c.r, c.b ), PREFIX(balance) );
}

vec3 PREFIX(pixel)( vec2 tc ) {
	vec4 src = INPUT1( tc );
	return src.rgb / max( src.a, 0.0001 );
}

// perceptual brightness
float PREFIX(luma)( vec3 c ) {
	return sqrt( max( dot( c, vec3( 0.2126, 0.7152, 0.0722 ) ), 0.0 ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec3 center = PREFIX(pixel)( tc );
	float diff = PREFIX(difference)( center );

	// Video chroma has a lower resolution than luma and is noisy. Average the
	// difference over neighbours of similar brightness, so that edges stay sharp.
	if ( PREFIX(smoothing) > 0.0 ) {
		float y = PREFIX(luma)( center );
		float sum = diff, weight = 1.0;
		for ( int j = -2; j <= 2; ++j ) {
			for ( int i = -2; i <= 2; ++i ) {
				if ( i == 0 && j == 0 )
					continue;
				vec3 c = PREFIX(pixel)( tc + vec2( float( i ), float( j ) ) * PREFIX(texel) );
				float dy = (PREFIX(luma)( c ) - y) / 0.05;
				float w = exp( -float( i * i + j * j ) / 4.0 - dy * dy );
				sum += w * PREFIX(difference)( c );
				weight += w;
			}
		}
		diff = mix( diff, sum / weight, PREFIX(smoothing) );
	}

	// the local screen color, the picked one where there is no screen around
	vec4 screen = INPUT2( tc );
	vec3 local = (screen.rgb + PREFIX(key_color) * 0.002) / (screen.a + 0.002);
	float full = max( PREFIX(difference)( local ), 0.01 );

	float alpha = 1.0 - clamp( PREFIX(gain) * diff / full, 0.0, 1.0 );
	alpha = clamp( (alpha - PREFIX(clip_black)) / max( PREFIX(clip_white) - PREFIX(clip_black), 0.001 ), 0.0, 1.0 );
	// r flags the solid pixels, a is the matte
	return vec4( vec3( step( 0.99, alpha ) ), alpha );
}
