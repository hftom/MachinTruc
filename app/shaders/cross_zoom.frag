// Both pictures are always zoomed in (never shown smaller than the frame, there are no edges to fill).
vec4 FUNCNAME( vec2 tc ) {
	float u = PREFIX(position);
	float z = PREFIX(zoom);
	float zoom_first = 1.0 + z * u;
	float zoom_second = 1.0 + z * (1.0 - u);
	// the blur follows the speed, and is none at the ends
	float spread = PREFIX(blur) * z * 0.3 * sin( 3.14159265 * u );
	const int N = 12;
	vec4 a = vec4( 0.0 );
	vec4 b = vec4( 0.0 );
	for ( int i = 0; i < N; ++i ) {
		float k = 1.0 + spread * float( i ) / float( N - 1 );
		a += INPUT1( vec2( 0.5 ) + (tc - vec2( 0.5 )) / (zoom_first * k) );
		b += INPUT2( vec2( 0.5 ) + (tc - vec2( 0.5 )) / (zoom_second * k) );
	}
	return mix( a / float( N ), b / float( N ), u );
}
