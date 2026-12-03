// Selection of the pixels close to a color. The comparison is made on encoded
// values, as picked on screen, with chroma and luma apart: unlike the hue, the
// chroma stays stable on grays, whites and shadows.

uniform vec2 PREFIX(texel);

// Rec.709 transfer curve
vec3 PREFIX(encode)( vec3 c ) {
	return mix( 4.5 * c, 1.099 * pow( c, vec3( 0.45 ) ) - 0.099, step( vec3( 0.018 ), c ) );
}

// luma, blue and red differences
vec3 PREFIX(ycc)( vec3 c ) {
	float y = dot( c, vec3( 0.2126, 0.7152, 0.0722 ) );
	return vec3( y, (c.b - y) / 1.8556, (c.r - y) / 1.5748 );
}

vec3 PREFIX(pixel)( vec2 tc ) {
	vec4 src = INPUT( tc );
	return PREFIX(ycc)( PREFIX(encode)( clamp( src.rgb / max( src.a, 0.0001 ), 0.0, 1.0 ) ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec3 center = PREFIX(pixel)( tc );

	// Video chroma has a lower resolution than luma and is noisy: average it
	// over neighbours of similar brightness, which keeps the edges sharp.
	vec2 chroma = center.yz;
	float weight = 1.0;
	for ( int j = -2; j <= 2; ++j ) {
		for ( int i = -2; i <= 2; ++i ) {
			if ( i == 0 && j == 0 )
				continue;
			vec3 c = PREFIX(pixel)( tc + vec2( float( i ), float( j ) ) * PREFIX(texel) );
			float dy = (c.x - center.x) / 0.05;
			float w = exp( -float( i * i + j * j ) / 4.0 - dy * dy );
			chroma += w * c.yz;
			weight += w;
		}
	}
	chroma /= weight;

	vec3 key = PREFIX(ycc)( PREFIX(key_color) );
	float d = length( vec3( chroma - key.yz, (center.x - key.x) * PREFIX(luma_weight) ) );

	// fully selected up to the tolerance, then fading over the softness
	float inner = PREFIX(tolerance) * 0.5;
	float outer = inner + max( PREFIX(softness) * 0.5, 0.002 );
	return vec4( 1.0 - smoothstep( inner, outer, d ) );
}
