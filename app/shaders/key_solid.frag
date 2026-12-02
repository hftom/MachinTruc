// Pixels well inside the subject, as (color * weight, weight). Once blurred,
// rgb / a is the local foreground color.
// INPUT1 is the image, INPUT2 the slightly blurred matte.

vec4 FUNCNAME( vec2 tc ) {
	vec4 src = INPUT1( tc );
	float w = smoothstep( 0.8, 1.0, INPUT2( tc ).r ) * src.a;
	return vec4( src.rgb / max( src.a, 0.0001 ) * w, w );
}
