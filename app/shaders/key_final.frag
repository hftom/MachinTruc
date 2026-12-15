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

// Video chroma has half the resolution of luma: close to the screen, it is a mix
// of both, which removing the screen color turns into olive or orange. Take the
// color of the subject a bit further inside, where the brightness is alike.
vec3 PREFIX(innerColor)( vec2 tc, vec3 fg, float alpha ) {
	const vec3 coefficients = vec3( 0.2126, 0.7152, 0.0722 );
	// pixels of the source, more on images above 1080 lines
	vec2 unit = PREFIX(texel) * max( 1.0, 1.0 / (PREFIX(texel).y * 1080.0) );

	// how close the screen is: right at the edge, or a bit further
	float near = alpha, far = alpha;
	for ( int i = 0; i < 8; ++i ) {
		float a = float( i ) * 0.785398;
		vec2 dir = vec2( cos( a ), sin( a ) ) * unit;
		near = min( near, INPUT2( tc + 4.0 * dir ).a );
		far = min( far, min( INPUT2( tc + 9.0 * dir ).a, INPUT2( tc + 18.0 * dir ).a ) );
	}
	near = 1.0 - smoothstep( 0.4, 0.9, near );
	far = 1.0 - smoothstep( 0.4, 0.9, far );
	if ( far <= 0.0 && near <= 0.0 )
		return fg;

	float luma = dot( fg, coefficients ) / alpha;
	vec4 sum = vec4( 0.0 );
	for ( int i = 0; i < 24; ++i ) {
		float a = float( i ) * 2.399963;
		float radius = 4.0 + 28.0 * float( i ) / 23.0;
		vec2 pos = tc + radius * vec2( cos( a ), sin( a ) ) * unit;
		float solid = smoothstep( 0.9, 1.0, INPUT2( pos ).a );
		if ( solid <= 0.0 )
			continue;
		vec4 s = INPUT1( pos );
		// dark pixels of a video can be a little below zero: neither colors nor square roots of that
		vec3 c = max( PREFIX(despill)( s.rgb / max( s.a, 0.0001 ) ), 0.0 );
		float y = dot( c, coefficients );
		float difference = (sqrt( y ) - sqrt( luma )) / 0.08;
		// the deeper inside, the more reliable
		float deep = INPUT5( pos ).a;
		float w = solid * (0.05 + deep * deep) * exp( -difference * difference );
		sum += w * vec4( c / max( y, 0.002 ), 1.0 );
	}
	if ( sum.a <= 0.0001 )
		return fg;

	vec3 chroma = sum.rgb / sum.a;
	float confidence = PREFIX(edge_color) * smoothstep( 0.02, 0.3, sum.a );
	vec3 own = fg / max( dot( fg, coefficients ), 0.00001 );
	// further from the edge, only along the green - magenta axis
	float excess = (own.g - 0.5 * (own.r + own.b)) - (chroma.g - 0.5 * (chroma.r + chroma.b));
	vec3 corrected = own;
	corrected.g -= far * max( excess, 0.0 );
	corrected = max( mix( corrected, chroma, near ), 0.0 );
	corrected /= max( dot( corrected, coefficients ), 0.001 );
	return mix( fg, corrected * dot( fg, coefficients ), confidence );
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
		vec3 front = max( PREFIX(despill)( solid.rgb / solid.a ), 0.0 );
		const vec3 coefficients = vec3( 0.2126, 0.7152, 0.0722 );
		float gain = dot( fg, coefficients ) / max( dot( front, coefficients ), 0.001 );
		fg = mix( fg, front * min( gain, 4.0 ), weight );
	}

	if ( PREFIX(edge_color) > 0.0 )
		fg = PREFIX(innerColor)( tc, fg, alpha );

	return vec4( clamp( fg, 0.0, alpha ), alpha ) * src.a;
}
