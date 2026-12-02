uniform sampler3D PREFIX(table);
uniform float PREFIX(size);
uniform vec3 PREFIX(domain_min);
uniform vec3 PREFIX(domain_range);

// Rec.709 transfer curve, as used by movit
vec3 PREFIX(encode)( vec3 c ) {
	return mix( 4.5 * c, 1.099 * pow( c, vec3( 0.45 ) ) - 0.099, step( vec3( 0.018 ), c ) );
}

vec3 PREFIX(decode)( vec3 c ) {
	return mix( c / 4.5, pow( (c + 0.099) / 1.099, vec3( 1.0 / 0.45 ) ), step( vec3( 0.081 ), c ) );
}

vec4 FUNCNAME( vec2 tc ) {
	vec4 src = INPUT( tc );
	if ( src.a <= 0.0 || PREFIX(intensity) <= 0.0 )
		return src;

	// the input is linear light with premultiplied alpha,
	// the table expects encoded values
	vec3 color = PREFIX(encode)( clamp( src.rgb / src.a, 0.0, 1.0 ) );
	vec3 pos = clamp( (color - PREFIX(domain_min)) / PREFIX(domain_range), 0.0, 1.0 );
	// aim at the centers of the texels
	pos = (pos * (PREFIX(size) - 1.0) + 0.5) / PREFIX(size);
	vec3 graded = clamp( texture( PREFIX(table), pos ).rgb, 0.0, 1.0 );
	color = mix( color, graded, PREFIX(intensity) );

	return vec4( PREFIX(decode)( color ) * src.a, src.a );
}
