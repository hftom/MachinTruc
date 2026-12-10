// A slow zoom into the Mandelbrot set, toward the valley of the seahorses, and back, fast enough to be seen in a few seconds. Smooth colors.
vec3 PREFIX(lin)( vec3 c ) { return pow( c, vec3( 2.2 ) ); }

vec4 FUNCNAME( vec2 tc ) {
	vec2 uv = ( tc - 0.5 ) * vec2( PREFIX(iwidth) / PREFIX(iheight), 1.0 );
	float t = PREFIX(time);
	// the zoom goes in at a constant speed, then out, over 20 seconds, as far as 32 bits can show
	float p = fract( t / 20.0 );
	float s = 1.0 - abs( 1.0 - 2.0 * p );
	s = s * s * ( 3.0 - 2.0 * s ) * 0.4 + s * 0.6;
	float zoom = exp( s * 9.0 );
	float angle = 0.15 * sin( t * 0.1 );
	mat2 rot = mat2( cos( angle ), sin( angle ), -sin( angle ), cos( angle ) );
	vec2 center = vec2( -0.743643887037151, 0.131825904205330 );
	vec2 c = center + rot * uv * 2.6 / zoom;

	vec2 z = vec2( 0.0 );
	float n = 0.0;
	float escaped = 0.0;
	const int MAXI = 400;
	float lim = 150.0 + 20.0 * s * 9.0;
	for ( int i = 0; i < MAXI; ++i ) {
		z = vec2( z.x * z.x - z.y * z.y, 2.0 * z.x * z.y ) + c;
		if ( dot( z, z ) > 256.0 || float( i ) > lim ) {
			escaped = dot( z, z ) > 256.0 ? 1.0 : 0.0;
			break;
		}
		n += 1.0;
	}
	vec3 col = vec3( 0.0 );
	if ( escaped > 0.5 ) {
		// the number of iterations, smoothed
		float sn = n - log2( log2( dot( z, z ) ) ) + 4.0;
		float v = sn * 0.045 + t * 0.03;
		col = 0.5 + 0.5 * cos( 6.2831853 * ( v + vec3( 0.0, 0.12, 0.30 ) ) );
		col *= 0.25 + 0.75 * smoothstep( 0.0, 6.0, sn );
	}
	return vec4( PREFIX(lin)( col ), 1.0 );
}
