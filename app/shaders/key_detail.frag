// Video chroma has half the resolution of luma, and so has the matte. Fit
// alpha = s * luma + o around each edge pixel to get the details back.
// INPUT1 is the image, INPUT2 the matte.

uniform vec2 PREFIX(texel);

float PREFIX(luma)( vec2 tc ) {
	vec4 src = INPUT1( tc );
	return sqrt( max( dot( src.rgb / max( src.a, 0.0001 ), vec3( 0.2126, 0.7152, 0.0722 ) ), 0.0 ) );
}

vec4 FUNCNAME( vec2 tc ) {
	float alpha = INPUT2( tc ).a;

	// leave flat areas alone
	float low = alpha, high = alpha;
	for ( int i = 0; i < 8; ++i ) {
		float a = float( i ) * 0.785398;
		float s = INPUT2( tc + 2.0 * vec2( cos( a ), sin( a ) ) * PREFIX(texel) ).a;
		low = min( low, s );
		high = max( high, s );
	}
	if ( high < 0.002 || low > 0.998 )
		return vec4( alpha );

	float si = 0.0, sp = 0.0, sip = 0.0, sii = 0.0;
	for ( int j = -3; j <= 3; ++j ) {
		for ( int i = -3; i <= 3; ++i ) {
			vec2 pos = tc + vec2( float( i ), float( j ) ) * PREFIX(texel);
			float y = PREFIX(luma)( pos );
			float p = INPUT2( pos ).a;
			si += y;
			sp += p;
			sip += y * p;
			sii += y * y;
		}
	}
	si /= 49.0;
	sp /= 49.0;
	float s = (sip / 49.0 - si * sp) / (max( sii / 49.0 - si * si, 0.0 ) + 0.0001);
	return vec4( clamp( s * (PREFIX(luma)( tc ) - si) + sp, 0.0, 1.0 ) );
}
