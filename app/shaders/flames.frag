// Flames rising from the opaque parts of the input, wherever it is not opaque.
// tc.y grows upwards. Distances are relative to the image height.

float PREFIX(hash)( vec2 p ) {
	vec3 p3 = fract( vec3( p.xyx ) * 0.1031 );
	p3 += dot( p3, p3.yzx + 33.33 );
	return fract( (p3.x + p3.y) * p3.z );
}

// value noise, in [-1, 1]
float PREFIX(noise)( vec2 p ) {
	vec2 i = floor( p );
	vec2 f = fract( p );
	f = f * f * (3.0 - 2.0 * f);
	float v = mix( mix( PREFIX(hash)( i ), PREFIX(hash)( i + vec2( 1.0, 0.0 ) ), f.x ),
		mix( PREFIX(hash)( i + vec2( 0.0, 1.0 ) ), PREFIX(hash)( i + vec2( 1.0, 1.0 ) ), f.x ), f.y );
	return v * 2.0 - 1.0;
}

float PREFIX(fbm)( vec2 p ) {
	float f = 0.5 * PREFIX(noise)( p );
	f += 0.25 * PREFIX(noise)( p * 2.03 );
	f += 0.125 * PREFIX(noise)( p * 4.01 );
	return f / 0.875;
}

// INPUT1 is the image, INPUT2 the same image blurred. The flames are only built
// from the blurred alpha: sampling the sharp one at a few distances would draw
// as many copies of the contour.

// nothing burns outside of the image
float PREFIX(soft)( vec2 p ) {
	if ( any( lessThan( p, vec2( 0.0 ) ) ) || any( greaterThan( p, vec2( 1.0 ) ) ) )
		return 0.0;
	return INPUT2( p ).a;
}

// dark red, orange, then pale yellow (linear light), premultiplied
vec4 PREFIX(color)( float heat ) {
	vec3 col = vec3( smoothstep( 0.0, 0.5, heat ),
		0.65 * pow( heat, 3.5 ),
		0.3 * pow( heat, 12.0 ) );
	float alpha = smoothstep( 0.02, 0.6, heat );
	return vec4( col * alpha, alpha );
}

// a fire burning just below the image, whatever the image contains
vec4 PREFIX(from_bottom)( vec2 pos ) {
	float t = PREFIX(time);
	float turb = PREFIX(turbulence);

	// some places along the bottom burn higher than others
	float spots = PREFIX(fbm)( vec2( pos.x * 5.0, t * 0.9 ) );
	float top = PREFIX(height) * (1.0 + 0.7 * spots * turb);

	// sway, then tongues of two sizes scrolling upwards
	pos.x += 0.025 * turb * PREFIX(fbm)( pos * vec2( 6.0, 5.0 ) - vec2( 0.0, t * 1.5 ) );
	float tongues = PREFIX(fbm)( pos * vec2( 16.0, 7.0 ) - vec2( 0.0, t * 2.8 ) );
	float shred = PREFIX(fbm)( pos * vec2( 42.0, 22.0 ) - vec2( 0.0, t * 6.0 ) );

	// 0 at the bottom, 1 at the top of the flames
	float y = pos.y / max( top, 0.001 );
	float heat = 0.9 - 0.8 * y + turb * (tongues + 0.5 * shred) * (0.25 + 0.6 * y);
	// nothing remains far above
	heat *= 1.0 - smoothstep( 1.0, 1.6, y );
	heat = clamp( heat * PREFIX(intensity), 0.0, 1.0 );

	// let the image show through the upper part
	return PREFIX(color)( heat ) * (1.0 - 0.4 * clamp( y, 0.0, 1.0 ));
}

vec4 FUNCNAME( vec2 tc ) {
	vec4 src = INPUT1( tc );
	if ( PREFIX(height) <= 0.0 )
		return src;

	float aspect = PREFIX(aspect);
	// isotropic coordinates
	vec2 pos = vec2( tc.x * aspect, tc.y );
	float t = PREFIX(time);

	if ( PREFIX(bottom) > 0.5 ) {
		// in front of the image
		vec4 fire = PREFIX(from_bottom)( pos );
		return fire + (1.0 - fire.a) * src;
	}

	// the flames around the contour only show where the image is not opaque
	if ( src.a >= 1.0 )
		return src;

	// two layers of displacement scrolling upwards
	vec2 q = pos * vec2( 22.0, 14.0 );
	vec2 wave = vec2( PREFIX(fbm)( q - vec2( 0.0, t * 3.5 ) ),
		PREFIX(fbm)( q + vec2( 17.3, 5.1 ) - vec2( 0.0, t * 4.5 ) ) );

	// how close is something burning below this pixel
	float heat = 0.0;
	for ( int i = 1; i <= 48; ++i ) {
		float d = float( i ) / 48.0;
		vec2 p = tc;
		p.y -= d * PREFIX(height) * (1.0 + 0.5 * wave.y * PREFIX(turbulence));
		p.x += wave.x * sqrt( d ) * PREFIX(height) * 0.5 * PREFIX(turbulence) / aspect;
		float fuel = smoothstep( 0.0, 0.6, PREFIX(soft)( p ) );
		heat = max( heat, fuel * pow( 1.0 - d, 1.3 ) );
	}

	// a thinner halo all around the contour: the blurred alpha itself, wavering
	vec2 shake = wave * PREFIX(height) * 0.07 * PREFIX(turbulence);
	shake.x /= aspect;
	heat = max( heat, smoothstep( 0.0, 0.65, PREFIX(soft)( tc + shake ) ) );

	// tear the flames apart, more and more as they rise
	float shred = PREFIX(fbm)( pos * vec2( 45.0, 25.0 ) - vec2( 0.0, t * 7.0 ) );
	heat += shred * PREFIX(turbulence) * 0.9 * heat * (1.3 - heat);
	heat = clamp( heat * PREFIX(intensity), 0.0, 1.0 );

	// premultiplied: flames go behind the input
	return src + (1.0 - src.a) * PREFIX(color)( heat );
}
