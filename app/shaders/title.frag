uniform sampler2D PREFIX(image);
uniform vec2 PREFIX(position);
uniform vec2 PREFIX(image_size);
uniform vec2 PREFIX(frame_size);

vec3 PREFIX(decode)( vec3 c ) {
	return mix( c / 4.5, pow( (c + 0.099) / 1.099, vec3( 1.0 / 0.45 ) ), step( vec3( 0.081 ), c ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec4 background = INPUT( tc );
	// pixels from the top left corner
	vec2 uv = (vec2( tc.x, 1.0 - tc.y ) * PREFIX(frame_size) - PREFIX(position)) / PREFIX(image_size);
	if ( any( lessThan( uv, vec2( 0.0 ) ) ) || any( greaterThan( uv, vec2( 1.0 ) ) ) )
		return background;
	// encoded colors, premultiplied
	vec4 color = tex2D( PREFIX(image), uv );
	if ( color.a <= 0.0 )
		return background;
	float alpha = color.a * PREFIX(opacity);
	return vec4( PREFIX(decode)( color.rgb / color.a ) * alpha, alpha ) + (1.0 - alpha) * background;
}
