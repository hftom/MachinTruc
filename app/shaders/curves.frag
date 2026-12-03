uniform sampler2D PREFIX(table);

// Rec.709 transfer curve, as used by movit
vec3 PREFIX(encode)( vec3 c ) {
	return mix( 4.5 * c, 1.099 * pow( c, vec3( 0.45 ) ) - 0.099, step( vec3( 0.018 ), c ) );
}

vec3 PREFIX(decode)( vec3 c ) {
	return mix( c / 4.5, pow( (c + 0.099) / 1.099, vec3( 1.0 / 0.45 ) ), step( vec3( 0.081 ), c ) );
}

// aim at the centers of the texels
float PREFIX(position)( float v ) {
	return (v * 1023.0 + 0.5) / 1024.0;
}

vec4 FUNCNAME( vec2 tc ) {
	vec4 src = INPUT( tc );
	if ( src.a <= 0.0 || PREFIX(intensity) <= 0.0 )
		return src;

	// the curves apply to encoded values, the input is linear and premultiplied
	vec3 color = PREFIX(encode)( clamp( src.rgb / src.a, 0.0, 1.0 ) );
	vec3 graded = vec3( tex2D( PREFIX(table), vec2( PREFIX(position)( color.r ), 0.5 ) ).r,
		tex2D( PREFIX(table), vec2( PREFIX(position)( color.g ), 0.5 ) ).g,
		tex2D( PREFIX(table), vec2( PREFIX(position)( color.b ), 0.5 ) ).b );
	color = mix( color, graded, PREFIX(intensity) );

	return vec4( PREFIX(decode)( color ) * src.a, src.a );
}
