// Selection of an ellipse, a rounded rectangle, or of one side of a line with a
// gradient across it.
// Positions and sizes are fractions of the image, y offsets go downwards.

uniform vec2 PREFIX(size);

vec4 FUNCNAME( vec2 tc ) {
	// pixels in display proportions, relative to the center of the shape
	vec2 p = (tc - 0.5) * PREFIX(size) - vec2( PREFIX(center_x), -PREFIX(center_y) ) * PREFIX(size);
	p.x *= PREFIX(sar);
	// the shape turns counterclockwise, so turn the point clockwise
	float s = sin( PREFIX(angle) ), c = cos( PREFIX(angle) );
	p = vec2( c * p.x + s * p.y, c * p.y - s * p.x );

	// what is above the line is selected, its width is a fraction of the height
	if ( PREFIX(shape_type) > 1.5 ) {
		float half_width = max( 0.5 * PREFIX(gradient) * PREFIX(size).y, 0.5 );
		return vec4( smoothstep( -half_width, half_width, p.y ) );
	}

	vec2 radius = max( 0.5 * vec2( PREFIX(shape_width) * PREFIX(sar), PREFIX(shape_height) ) * PREFIX(size), vec2( 0.5 ) );

	// signed distance to the border, in pixels
	float d;
	if ( PREFIX(shape_type) > 0.5 ) {
		float corner = PREFIX(rounding) * min( radius.x, radius.y );
		vec2 q = abs( p ) - radius + corner;
		d = length( max( q, 0.0 ) ) + min( max( q.x, q.y ), 0.0 ) - corner;
	}
	else {
		// approximation, exact on the border
		float k0 = length( p / radius );
		float k1 = length( p / (radius * radius) );
		d = k1 > 0.0 ? k0 * (k0 - 1.0) / k1 : -min( radius.x, radius.y );
	}

	float soft = max( PREFIX(feather) * PREFIX(size).x, 1.0 );
	return vec4( 1.0 - smoothstep( -0.5 * soft, 0.5 * soft, d ) );
}
