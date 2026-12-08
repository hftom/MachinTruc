// The second picture is where "revealed" is 1. The edge goes from nothing revealed (position 0) to everything
// revealed (position 1), whatever the shape, even with a soft edge.

// the edge of a shape which grows from the middle: d is the distance, up to far in the corners
float PREFIX(grow)( float d, float far, float soft ) {
	if ( PREFIX(invert) != 0 ) {
		// the first one shrinks into the middle
		float edge = (1.0 - PREFIX(position)) * (far + soft) - soft * 0.5;
		return smoothstep( edge - soft * 0.5, edge + soft * 0.5, d );
	}
	float edge = PREFIX(position) * (far + soft) - soft * 0.5;
	return 1.0 - smoothstep( edge - soft * 0.5, edge + soft * 0.5, d );
}

vec4 FUNCNAME( vec2 tc ) {
	float soft = max( PREFIX(softness), 0.0001 );
	// square pixels, the middle of the picture at 0, the height from -0.5 to 0.5
	vec2 p = (tc - vec2( 0.5 )) * vec2( PREFIX(aspect), 1.0 );
	vec2 dir = vec2( cos( PREFIX(angle) ), sin( PREFIX(angle) ) );
	float revealed;
	if ( PREFIX(shape) == 1 ) {
		// a circle from the middle, up to the corners
		revealed = PREFIX(grow)( length( p ), 0.5 * length( vec2( PREFIX(aspect), 1.0 ) ), soft );
	}
	else if ( PREFIX(shape) == 3 ) {
		// a rectangle of the shape of the picture: 1 is where it reaches the corners
		vec2 q = abs( p ) / vec2( 0.5 * PREFIX(aspect), 0.5 );
		revealed = PREFIX(grow)( max( q.x, q.y ), 1.0, soft );
	}
	else if ( PREFIX(shape) == 4 ) {
		// a diamond, whose corners reach the corners of the picture when it is at 2
		vec2 q = abs( p ) / vec2( 0.5 * PREFIX(aspect), 0.5 );
		revealed = PREFIX(grow)( q.x + q.y, 2.0, soft );
	}
	else if ( PREFIX(shape) == 2 ) {
		// a hand turning clockwise from the top; the softness is a share of the turn
		const float TWOPI = 6.28318530718;
		float a = atan( p.x, p.y );
		if ( a < 0.0 )
			a += TWOPI;
		a /= TWOPI;
		float s = soft * 0.25;
		float edge = PREFIX(position) * (1.0 + s) - s * 0.5;
		revealed = 1.0 - smoothstep( edge - s * 0.5, edge + s * 0.5, a );
	}
	else if ( PREFIX(shape) == 5 ) {
		// slats across the direction of the angle, each one opening from its side
		float half_extent = 0.5 * (abs( dir.x ) * PREFIX(aspect) + abs( dir.y ));
		float k = (dot( p, dir ) + half_extent) / (2.0 * half_extent) * PREFIX(count);
		float f = clamp( fract( k ), 0.0, 1.0 );
		float s = soft * 0.5;
		float edge = PREFIX(position) * (1.0 + s) - s * 0.5;
		revealed = 1.0 - smoothstep( edge - s * 0.5, edge + s * 0.5, f );
	}
	else {
		// a line, which moves in the direction of the angle (0: from the left to the right)
		float half_extent = 0.5 * (abs( dir.x ) * PREFIX(aspect) + abs( dir.y ));
		float d = dot( p, dir );
		float edge = mix( -half_extent - soft * 0.5, half_extent + soft * 0.5, PREFIX(position) );
		revealed = 1.0 - smoothstep( edge - soft * 0.5, edge + soft * 0.5, d );
	}
	return mix( INPUT1( tc ), INPUT2( tc ), revealed );
}
