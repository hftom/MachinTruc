// The look of an old film. The defects change at the speed of the film, not of the video.
uniform vec2 PREFIX(size);

// a hash without sin(): the sin of a large number has no precision left in a float, and the
// defects of a film of some minutes would be the same, or none
float PREFIX(hash)( float p ) {
	p = fract( p * 0.1031 );
	p *= p + 33.33;
	p *= p + p;
	return fract( p );
}

float PREFIX(hash2)( vec2 p ) {
	vec3 p3 = fract( vec3( p.xyx ) * 0.1031 );
	p3 += dot( p3, p3.yzx + 33.33 );
	return fract( ( p3.x + p3.y ) * p3.z );
}

float PREFIX(noise)( float x ) {
	float i = floor( x ), f = fract( x );
	return mix( PREFIX(hash)( i ), PREFIX(hash)( i + 1.0 ), f * f * ( 3.0 - 2.0 * f ) );
}

vec4 FUNCNAME( vec2 tc ) {
	// the number of the image of the film, and the size of a pixel of a film of 720 lines
	// the number of the image of the film: it starts again after four minutes, which nobody sees
	float t = mod( floor( PREFIX(time) * PREFIX(fps) ), 4096.0 );
	float scale = PREFIX(size).y / 720.0;
	float aspect = PREFIX(size).x / PREFIX(size).y;

	// the picture jumps a little in its gate, and the whole film breathes
	vec2 shift = ( vec2( PREFIX(hash)( t * 1.7 ), PREFIX(hash)( t * 2.3 + 5.0 ) ) - 0.5 ) * 0.012 * PREFIX(jitter);
	shift.y += 0.004 * PREFIX(jitter) * ( PREFIX(hash)( floor( t / 7.0 ) ) - 0.5 );
	vec2 p = tc + shift;
	vec4 src = INPUT( clamp( p, 0.0, 1.0 ) );
	vec3 c = src.rgb;

	// exposure which goes up and down, quickly and slowly
	float exposure = 1.0 + PREFIX(flicker) * ( 0.25 * ( PREFIX(hash)( t * 3.1 ) - 0.5 ) + 0.12 * ( PREFIX(noise)( PREFIX(time) * 1.3 ) - 0.5 ) );
	c *= exposure;

	// the colors fade, and go toward a sepia
	float luma = dot( c, vec3( 0.2126, 0.7152, 0.0722 ) );
	c = mix( c, vec3( luma ), 0.8 * PREFIX(desaturate) );
	// the tint of a sepia, in linear light, with the luminance kept
	vec3 tint = vec3( 1.0, 0.66, 0.36 );
	tint /= dot( tint, vec3( 0.2126, 0.7152, 0.0722 ) );
	c = mix( c, luma * tint, PREFIX(sepia) );
	// a bit more contrast, as the film was hard
	c = mix( c, c * c * ( 3.0 - 2.0 * c ), 0.25 * ( PREFIX(desaturate) + PREFIX(sepia) ) );

	// the grain, a little different at each image, bigger in the dark
	vec2 cell = floor( tc * PREFIX(size) / max( scale * 1.3, 1.0 ) );
	float g = PREFIX(hash2)( cell + t * 17.0 ) + PREFIX(hash2)( cell * 1.37 + t * 29.0 + 3.0 ) - 1.0;
	c *= 1.0 + g * 0.55 * PREFIX(grain) * ( 1.3 - 0.6 * clamp( luma * 2.0, 0.0, 1.0 ) );

	// the scratches: thin and almost straight vertical lines, as long as the picture or a part of it.
	// Two stay for seconds, scratched on the film for good, and tremble a little from an image to
	// the next one; two are short lived. They are broken along their length.
	float s = 0.0;
	for ( int i = 0; i < 4; ++i ) {
		float life = i < 2 ? 40.0 : 3.0;
		float seed = floor( ( t + float( i ) * 17.0 ) / life ) + float( i ) * 101.0;
		float present = step( 1.0 - 0.9 * PREFIX(scratches), PREFIX(hash)( seed * 1.31 ) );
		float x = PREFIX(hash)( seed * 2.17 ) + 0.0012 * sin( tc.y * 3.0 + seed ) + ( PREFIX(hash)( t * 1.9 + float( i ) ) - 0.5 ) * 0.0015;
		// about one pixel, a little wider for some
		float w = ( 0.8 + 0.8 * PREFIX(hash)( seed * 3.9 ) ) * scale / PREFIX(size).x;
		float line = smoothstep( w, 0.0, abs( tc.x - x ) );
		// a part of the height, with holes and a speckled light
		float start = PREFIX(hash)( seed * 6.1 ) * 0.5;
		float extent = ( i < 2 ? 0.6 : 0.25 ) + 0.4 * PREFIX(hash)( seed * 7.7 );
		float along = smoothstep( start, start + 0.03, tc.y ) * smoothstep( start + extent + 0.03, start + extent, tc.y );
		float holes = smoothstep( 0.25, 0.45, PREFIX(noise)( tc.y * 9.0 + seed ) );
		float speckle = 0.55 + 0.45 * PREFIX(noise)( tc.y * 140.0 + t * 3.0 );
		// most are light, those scratched in the emulsion are dark
		float sign = PREFIX(hash)( seed * 5.3 ) > 0.25 ? 1.0 : -0.7;
		s += present * line * along * holes * speckle * sign;
	}
	c += vec3( 0.8 ) * max( s, 0.0 ) * ( 0.5 + 0.5 * PREFIX(scratches) );
	c *= 1.0 - 0.6 * max( -s, 0.0 );

	// the dust: dark and light specks which are there for one image
	float d = 0.0;
	for ( int i = 0; i < 10; ++i ) {
		float k = t * 9.0 + float( i ) * 7.0;
		vec2 pos = vec2( PREFIX(hash)( k * 1.13 ), PREFIX(hash)( k * 1.77 + 4.0 ) );
		float present = step( 1.0 - 0.8 * PREFIX(dust), PREFIX(hash)( k * 2.9 ) );
		float r = ( 2.5 + 9.0 * PREFIX(hash)( k * 3.3 ) * PREFIX(hash)( k * 3.3 ) ) * scale / PREFIX(size).y;
		vec2 dv = ( tc - pos ) * vec2( aspect, 1.0 );
		// a speck is a bit irregular
		float irregular = 1.0 + 0.5 * sin( atan( dv.y, dv.x ) * 3.0 + k );
		float speck = smoothstep( r * irregular, r * irregular * 0.5, length( dv ) );
		d += present * speck * ( PREFIX(hash)( k * 4.1 ) > 0.45 ? 1.0 : -1.0 );
	}
	c = c * ( 1.0 - 0.8 * clamp( -d, 0.0, 1.0 ) ) + vec3( 0.35 ) * clamp( d, 0.0, 1.0 );

	// the corners are darker, and the exposure is not even
	vec2 q = ( tc - 0.5 ) * vec2( aspect, 1.0 );
	float v = smoothstep( 0.35, 1.1, length( q ) );
	c *= 1.0 - PREFIX(vignette) * 0.85 * v * v;

	return vec4( max( c, vec3( 0.0 ) ), src.a );
}
