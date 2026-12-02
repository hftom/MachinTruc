// Last pass of the chroma key: edge refinement, removal of the screen color
// mixed in the edges, spill suppression.
// INPUT1 is the image, INPUT2 the matte, INPUT3 the blurred matte,
// INPUT4 the blurred screen pixels, INPUT5 the blurred core of the subject,
// INPUT6 the blurred solid pixels.

uniform vec2 PREFIX(texel);

// remove the reflections of the screen
vec3 PREFIX(despill)( vec3 c ) {
	if ( PREFIX(blue) > 0.5 )
		c = c.rbg;
	float limit = 0.5 * max( c.r, c.b ) + 0.25 * (c.r + c.b);
	// above 1, the limit gets stricter
	limit = mix( limit, 0.5 * (c.r + c.b), clamp( PREFIX(spill) - 1.0, 0.0, 1.0 ) );
	float excess = max( c.g - limit, 0.0 ) * min( PREFIX(spill), 1.0 );
	c.g -= excess;
	if ( PREFIX(blue) > 0.5 )
		c = c.rbg;
	// give back part of the lost brightness, all of it would turn dark hair grey
	return c + 0.3 * excess * (PREFIX(blue) > 0.5 ? 0.0722 : 0.7152);
}

vec4 FUNCNAME( vec2 tc ) {
	vec4 src = INPUT1( tc );
	float alpha = INPUT2( tc ).a;

	if ( PREFIX(soften) > 0.0 ) {
		float sum = alpha;
		for ( int i = 0; i < 16; ++i ) {
			float a = float( i ) * 0.392699;
			float r = (i / 2 * 2 == i) ? 1.0 : 0.5;
			sum += INPUT2( tc + r * PREFIX(soften) * vec2( cos( a ), sin( a ) ) * PREFIX(texel) ).a;
		}
		alpha = sum / 17.0;
	}

	// pull the edges inwards
	if ( PREFIX(shrink) > 0.0 )
		alpha = min( alpha, clamp( 2.0 * INPUT3( tc ).a - 1.0, 0.0, 1.0 ) );

	// Screen light reflected by the subject looks like transparency. Whatever is
	// surrounded by the subject is made opaque, edges are left alone.
	alpha = mix( alpha, 1.0, PREFIX(fill) * smoothstep( 0.9, 0.98, INPUT5( tc ).a ) );

	if ( PREFIX(show_matte) > 0.5 ) {
		// compensate the output gamma, gray levels then read as opacity
		return vec4( vec3( pow( alpha * src.a, 2.2 ) ), 1.0 );
	}

	if ( alpha <= 0.0 || src.a <= 0.0 )
		return vec4( 0.0 );

	vec3 color = src.rgb / src.a;
	vec4 screen = INPUT4( tc );
	vec3 local = (screen.rgb + PREFIX(key_color) * 0.002) / (screen.a + 0.002);

	// color = alpha * foreground + (1 - alpha) * screen,
	// this is the premultiplied foreground
	vec3 fg = clamp( color - (1.0 - alpha) * local, 0.0, alpha );

	fg = PREFIX(despill)( fg );

	// What is left of the screen color in semi transparent pixels is hard to
	// separate: keep their brightness, but take the hue of the subject nearby.
	vec4 solid = INPUT6( tc );
	float weight = PREFIX(edge_color) * (1.0 - smoothstep( 0.7, 0.98, alpha ))
		* smoothstep( 0.002, 0.03, solid.a );
	if ( weight > 0.0 ) {
		vec3 front = PREFIX(despill)( solid.rgb / solid.a );
		const vec3 coefficients = vec3( 0.2126, 0.7152, 0.0722 );
		float gain = dot( fg, coefficients ) / max( dot( front, coefficients ), 0.001 );
		fg = mix( fg, front * min( gain, 4.0 ), weight );
	}

	return vec4( min( fg, vec3( alpha ) ), alpha ) * src.a;
}
