// The color difference alone misjudges the opacity of edges when the subject is
// not neutral. Where both the local screen and foreground colors are known, place
// the pixel between them instead.
// INPUT1 is the image, INPUT2 the matte, INPUT3 the blurred solid pixels,
// INPUT4 the blurred screen pixels.

vec4 FUNCNAME( vec2 tc ) {
	float alpha = INPUT2( tc ).a;
	// certainly screen
	if ( alpha <= 0.0 )
		return vec4( 0.0 );

	vec4 solid = INPUT3( tc );
	vec4 screen = INPUT4( tc );
	vec4 src = INPUT1( tc );
	vec3 color = src.rgb / max( src.a, 0.0001 );
	vec3 back = (screen.rgb + PREFIX(key_color) * 0.002) / (screen.a + 0.002);
	vec3 front = solid.rgb / max( solid.a, 0.000001 );
	vec3 axis = front - back;
	float len2 = dot( axis, axis );

	float t = clamp( dot( color - back, axis ) / max( len2, 0.00001 ), 0.0, 1.0 );
	// does the model explain the pixel ?
	float residual = length( color - back - t * axis ) / sqrt( max( len2, 0.00001 ) );
	float confidence = smoothstep( 0.002, 0.03, solid.a )
		* (1.0 - smoothstep( 0.1, 0.35, residual ))
		* smoothstep( 0.01, 0.05, len2 )
		// only close to the screen
		* smoothstep( 0.005, 0.05, screen.a );
	t = clamp( (t - PREFIX(clip_black)) / max( PREFIX(clip_white) - PREFIX(clip_black), 0.001 ), 0.0, 1.0 );
	return vec4( mix( alpha, t, confidence ) );
}
