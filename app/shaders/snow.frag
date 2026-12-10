// Snow falling in front of the picture. Seven depths of flakes, from the specks far away, small and
// slow, to the big soft flakes near the camera, fast and out of focus. A flake sways as it falls, the
// wind pushes the whole snow, and the air is a little veiled and cold.
// Everything comes from the time alone, so a given moment looks the same however it is reached.
uniform vec2 PREFIX(size);

float PREFIX(hash)( vec2 p ) {
	vec3 p3 = fract( vec3( p.xyx ) * 0.1031 );
	p3 += dot( p3, p3.yzx + 33.33 );
	return fract( ( p3.x + p3.y ) * p3.z );
}

vec3 PREFIX(hash3)( vec2 p ) {
	vec3 p3 = fract( vec3( p.xyx ) * vec3( 0.1031, 0.1030, 0.0973 ) );
	p3 += dot( p3, p3.yzx + 33.33 );
	return fract( ( p3.xxy + p3.yzz ) * p3.zyx );
}

float PREFIX(noise)( vec2 p ) {
	vec2 i = floor( p ), f = fract( p );
	f = f * f * ( 3.0 - 2.0 * f );
	return mix( mix( PREFIX(hash)( i ), PREFIX(hash)( i + vec2( 1.0, 0.0 ) ), f.x ),
		mix( PREFIX(hash)( i + vec2( 0.0, 1.0 ) ), PREFIX(hash)( i + vec2( 1.0, 1.0 ) ), f.x ), f.y );
}

// The flakes of one depth, d from 0 (far) to 1 (near), drawn over col. They are in the cells of a grid
// which goes down with the speed of the depth, and is turned by its own angle so that no two depths show
// the same rows. Each cell holds a flake, or none; the snow is thicker here and thinner there, and the
// flake sways in its cell. vf is the speed of the flakes, as a part of the one of the depth.
void PREFIX(layer)( inout vec3 col, vec2 p, float d, float seed, float vf, float aspect ) {
	float t = PREFIX(time);
	float px = 1.0 / PREFIX(size).y;
	float r = mix( 0.0012, 0.032, d * d ) * PREFIX(flake);
	// out of focus: little for what is far, much for what is near
	const float focus = 0.45;
	float blurR = PREFIX(blur) * 0.05 * ( d > focus ? pow( d - focus, 1.3 ) * 2.5 : ( focus - d ) * 0.12 );
	float R = r + blurR;
	float cell = max( 7.0 * R, 0.022 * ( 1.0 - d ) );

	// what is near goes down faster, and the wind pushes it more; it comes in gusts
	float v = mix( 0.045, 0.36, d ) * PREFIX(speed) * vf;
	float wk = PREFIX(wind) * ( 0.03 + 0.25 * d );
	vec2 pw = vec2( p.x - wk * ( t + 0.8 * sin( t * 0.37 + seed ) ), p.y + v * t );
	float ang = 6.2831 * PREFIX(hash)( vec2( seed, 11.0 ) );
	vec2 cs = vec2( cos( ang ), sin( ang ) );
	vec2 q = vec2( cs.x * pw.x + cs.y * pw.y, -cs.y * pw.x + cs.x * pw.y ) / cell + seed * 19.7;
	vec2 id = floor( q );
	vec3 h = PREFIX(hash3)( id + seed );
	// the snow comes in clouds: thick, then thin, and they go down with the flakes
	float clouds = mix( 0.35, 1.65, smoothstep( 0.25, 0.75, 0.6 * PREFIX(noise)( q * 0.07 + seed * 3.1 ) + 0.4 * PREFIX(noise)( q * 0.19 + seed * 5.3 ) ) );
	if ( h.x >= PREFIX(amount) * 0.65 * mix( 1.0, 0.50, d ) * clouds )
		return;

	// the flake sways to and fro as it falls, each at its own pace
	vec3 h2 = PREFIX(hash3)( id + vec2( 7.7, 3.1 ) + seed );
	float fq = 0.8 + 2.2 * h2.x;
	float sw = ( sin( t * fq + 6.2831 * h2.y ) + 0.4 * sin( t * fq * 2.7 + 6.2831 * h2.z ) ) * 0.09 * PREFIX(flutter);
	vec2 centre = vec2( 0.5 + ( h.y - 0.5 ) * 0.45 + sw, 0.5 + ( h.z - 0.5 ) * 0.45 + 0.25 * sw );
	vec2 ddr = ( fract( q ) - centre ) * cell;
	vec2 dd = vec2( cs.x * ddr.x - cs.y * ddr.y, cs.y * ddr.x + cs.x * ddr.y );

	// no two flakes are alike: a few are big, many are small, some bright, some pale
	float hs = PREFIX(hash)( id * 1.37 + seed + 5.5 );
	float rf = r * mix( 0.30, 1.0, pow( hs, 1.6 ) );
	float shine = mix( 0.50, 1.0, PREFIX(hash)( id * 0.71 + seed + 9.1 ) );
	float Rf = rf + blurR;

	// the speed stretches it a little, in the time of the exposure
	float s = min( 0.6, v / 48.0 / Rf );
	vec2 e = vec2( dd.x, dd.y / ( 1.0 + s ) );

	// the shape: no flake is round. It is a longer or a rounder oval, with a bumpy edge, sometimes
	// two lobes joined, and it turns slowly as it falls, each at its own pace
	vec3 h3 = PREFIX(hash3)( id * 0.93 + seed + 2.2 );
	vec3 h4 = PREFIX(hash3)( id * 1.91 + seed + 7.7 );
	float ta = 6.2831 * h3.x + t * ( h3.y - 0.5 ) * 1.6;
	vec2 e2 = vec2( cos( ta ) * e.x + sin( ta ) * e.y, -sin( ta ) * e.x + cos( ta ) * e.y );
	float an = atan( e2.y, e2.x );
	float bump = 0.04 + 0.12 * h4.x;
	float edge = 1.0 + bump * ( 0.7 * sin( 2.0 * an + 6.2831 * h2.x ) + 0.8 * sin( 3.0 * an + 6.2831 * h2.y )
		+ 0.4 * sin( 4.0 * an + 6.2831 * h2.z ) );
	float dist = length( vec2( e2.x, e2.y / mix( 0.55, 1.0, h3.z ) ) ) / max( edge, 0.7 );
	if ( h4.z > 0.55 ) {
		vec2 lobe = vec2( cos( 6.2831 * h4.y ), sin( 6.2831 * h4.y ) ) * 0.75 * Rf;
		dist = min( dist, length( e2 - lobe ) / mix( 0.50, 0.75, h4.x ) );
	}

	// a disc, soft at the edge when it is out of focus; never thinner than a pixel
	float Rm = max( Rf, 0.8 * px );
	float a = 1.0 - smoothstep( max( rf * 0.30 - blurR * 0.5, 0.0 ), Rm + 0.7 * px, dist );
	if ( a <= 0.0 )
		return;
	// the light of a blurred flake is spread over a larger disc, and a small one is dimmer
	a *= 0.95 * shine * pow( rf / Rf, 1.5 ) * min( 1.0, Rf * Rf / ( Rm * Rm ) );
	// it turns as it falls and catches the light, or not
	a *= 0.78 + 0.22 * sin( t * ( 2.0 + 5.0 * h2.x ) + 40.0 * h.x );

	// white, as bright as the light of the scene where it is
	vec3 bg = INPUT( clamp( vec2( ( p.x - dd.x ) / aspect, p.y - dd.y ), 0.002, 0.998 ) ).rgb;
	float lit = clamp( dot( bg, vec3( 0.2126, 0.7152, 0.0722 ) ) * 3.0, 0.0, 1.0 );
	vec3 flakeColor = mix( vec3( 0.30, 0.32, 0.36 ), vec3( 0.88, 0.92, 1.0 ), lit );
	col = mix( col, flakeColor, a );
}

// The height of the snow on the ground at x, from the bottom of the picture. It builds up with the
// time: first patches, then a cover with dunes and little bumps.
float PREFIX(surface)( float x ) {
	float grow = ( 1.0 - exp( -2.5 * PREFIX(time) / max( PREFIX(buildup), 1.0 ) ) ) * min( 1.0, PREFIX(amount) * 3.0 );
	float dunes = PREFIX(noise)( vec2( x * 2.5, 1.7 ) ) * 0.7 + PREFIX(noise)( vec2( x * 7.0, 5.3 ) ) * 0.3;
	float bumps = PREFIX(noise)( vec2( x * 13.0, 4.1 ) ) * 0.35 + PREFIX(noise)( vec2( x * 34.0, 8.8 ) ) * 0.08;
	float shape = mix( dunes * 1.5 - 0.35, 0.45 + 0.9 * dunes, smoothstep( 0.2, 0.7, grow ) );
	return PREFIX(ground) * 0.30 * grow * max( shape + 0.25 * bumps, 0.0 );
}

// The snow on the ground, drawn over col: lit on top, bluish in its depth, a little grainy, with
// glints here and there.
void PREFIX(pile)( inout vec3 col, vec2 p, vec2 tc, float aspect ) {
	float s = PREFIX(surface)( p.x );
	float px = 1.0 / PREFIX(size).y;
	float depth = s - p.y;
	float cover = smoothstep( -1.5 * px, 1.5 * px, depth ) * smoothstep( 0.0, 0.003, s );
	if ( cover <= 0.0 )
		return;
	// as bright as the light around, which does not change from one place to the next
	float lum = 0.0;
	for ( int i = 0; i < 5; ++i )
		lum += 0.2 * dot( INPUT( vec2( 0.1 + 0.2 * float( i ), 0.15 ) ).rgb, vec3( 0.2126, 0.7152, 0.0722 ) );
	vec3 base = mix( vec3( 0.22, 0.25, 0.32 ), vec3( 0.95, 0.97, 1.0 ), clamp( lum * 5.0, 0.0, 1.0 ) );
	// the top catches the light, the slopes which face it more; deeper, it is in the shade
	float slope = ( PREFIX(surface)( p.x + 0.004 ) - PREFIX(surface)( p.x - 0.004 ) ) / 0.008;
	float top = exp( -max( depth, 0.0 ) / 0.012 );
	vec3 c = base * ( 1.0 + 0.30 * top - 0.30 * clamp( slope * 3.0, -1.0, 1.0 ) * top );
	c *= mix( vec3( 1.0 ), vec3( 0.84, 0.90, 1.0 ), smoothstep( 0.0, 0.10, depth ) );
	// the drifts: long soft waves, and the grain of the snow
	c *= 0.80 + 0.30 * PREFIX(noise)( vec2( p.x * 4.0, p.y * 16.0 + 3.0 ) ) + 0.16 * PREFIX(noise)( vec2( p.x * 9.0, p.y * 40.0 ) );
	c *= 0.96 + 0.06 * PREFIX(noise)( p * 120.0 ) + 0.04 * PREFIX(noise)( p * 300.0 );
	// the glints of the ice, which go on and off
	float g = PREFIX(hash)( floor( p / ( 2.0 * px ) ) );
	c += vec3( 0.9 ) * step( 0.9965, g ) * ( 0.5 + 0.5 * sin( PREFIX(time) * 2.5 + g * 900.0 ) ) * top;
	col = mix( col, c, cover );
}

vec4 FUNCNAME( vec2 tc ) {
	float aspect = PREFIX(size).x / PREFIX(size).y;
	vec2 p = vec2( tc.x * aspect, tc.y );
	vec4 src = INPUT( tc );
	vec3 col = src.rgb;

	// the air full of snow veils the distance, a little gray and cold
	float lum = dot( col, vec3( 0.2126, 0.7152, 0.0722 ) );
	col = mix( col, mix( vec3( lum ), vec3( 0.30, 0.33, 0.38 ), 0.5 ) + vec3( 0.02 ), PREFIX(mist) * PREFIX(amount) * 0.5 );
	col *= mix( vec3( 1.0 ), vec3( 0.92, 0.97, 1.06 ), PREFIX(tint) );

	// seven depths, in two sets of flakes each, which fall at different speeds. The far ones fall into the
	// snow on the ground, the near ones in front of it.
	for ( int i = 0; i < 7; ++i ) {
		if ( i == 4 && PREFIX(ground) > 0.0 )
			PREFIX(pile)( col, p, tc, aspect );
		float d = ( float( i ) + 0.5 ) / 7.0;
		PREFIX(layer)( col, p, d, float( 2 * i + 1 ), 0.82, aspect );
		PREFIX(layer)( col, p, d, float( 2 * i + 2 ), 1.18, aspect );
	}
	return vec4( col, src.a );
}
