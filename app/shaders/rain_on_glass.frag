// Rain on a window. The first input is the picture, the second the same blurred: the background out of
// focus, behind a glass which is clear. On the glass: drops at rest which grow and dry, drops which slide
// from time to time, leaving a thin wavy thread of water, and the fine droplets of the mist.
// A drop is a lens: it shows the picture upside down and smaller, with a dark edge at the top and the
// light gathered at the bottom. A thread of water is a very thin lens along its length.
// Everything comes from the time alone, so a given moment looks the same however it is reached.
uniform vec2 PREFIX(size);

// a hash without sin(), which keeps its quality for large numbers
float PREFIX(hash)( vec2 p ) {
	vec3 p3 = fract( vec3( p.xyx ) * 0.1031 );
	p3 += dot( p3, p3.yzx + 33.33 );
	return fract( ( p3.x + p3.y ) * p3.z );
}

// The picture at a point of the plane, as high as 1 and as wide as the picture is.
vec4 PREFIX(seen)( vec2 q ) {
	float aspect = PREFIX(size).x / PREFIX(size).y;
	return INPUT1( clamp( vec2( q.x / aspect, q.y ), 0.002, 0.998 ) );
}

// What is known of a drop besides its place: its tail (0 to 1, when it slides it pulls one upward) and
// the seed of the shape of its edge, in one number. The seed belongs to the drop, not to its place, so that
// a drop which grows, dries or slides keeps its shape and does not turn.
float PREFIX(shape)( float tail, float seed ) {
	return tail + 2.0 * floor( seed * 255.0 );
}

// The distance to the middle of a drop, in radii. A drop at rest is a little taller than wide, and the
// one which slides is longer. No drop is a circle: the edge is irregular.
float PREFIX(radii)( vec2 d, float tw, float r ) {
	float k = floor( tw * 0.5 );
	float tail = tw - 2.0 * k;
	// each drop has its own proportions, its own lean and its own irregularities, from its seed
	vec3 h = vec3( PREFIX(hash)( vec2( k, 1.7 ) ), PREFIX(hash)( vec2( k, 5.3 ) ), PREFIX(hash)( vec2( k, 9.1 ) ) );
	vec3 ph = 6.2831 * vec3( PREFIX(hash)( vec2( k, 2.9 ) ), PREFIX(hash)( vec2( k, 7.7 ) ), PREFIX(hash)( vec2( k, 3.3 ) ) );
	float t = clamp( d.y / r, 0.0, 1.6 );
	d.x *= 1.0 + tail * 0.40 * t;
	// a drop at rest leans, the one which slides hangs straight
	float lean = ( h.y - 0.5 ) * 1.1 * ( 1.0 - tail );
	d = vec2( cos( lean ) * d.x - sin( lean ) * d.y, sin( lean ) * d.x + cos( lean ) * d.y );
	// from tall and narrow to low and wide, of the same area
	float wide = sqrt( 0.72 + 0.55 * h.x );
	d.x /= wide;
	d.y *= wide;
	d.y *= d.y > 0.0 ? mix( 0.90, 0.72, tail ) : mix( 0.90, 1.0, tail );
	float a = atan( d.y, d.x );
	float A = 0.02 + 0.11 * h.z;
	float edge = 1.0 + A * ( 0.55 * sin( 2.0 * a + ph.z ) + 0.8 * sin( 3.0 * a + ph.x ) + 0.5 * sin( 5.0 * a + ph.y ) );
	return length( d ) / r / edge;
}

// what is seen in a drop of this middle and radius, at p
vec3 PREFIX(lens)( vec2 p, vec2 c, float r, float tw, vec3 fog ) {
	vec2 d = p - c;
	float q = PREFIX(radii)( d, tw, r );
	vec2 n = d / r;
	// The drop shows a wider part of the scene than it is, turned over: more so near its edge.
	float m = ( 1.4 + 3.2 * PREFIX(refraction) ) * ( 1.0 + 0.45 * q * q );
	vec3 col = PREFIX(seen)( c - d * m ).rgb;
	// a little of the mist, and a dark edge, darker at the top where the light is lost
	col = mix( col, fog, 0.10 );
	col *= 0.92 - 0.58 * smoothstep( 0.55, 1.0, q ) * ( 0.55 + 0.45 * smoothstep( -0.2, 0.7, n.y ) );
	// the light which crosses the drop gathers at its lower edge
	col += col * 1.1 * smoothstep( 0.35, 0.95, q ) * smoothstep( 0.0, -0.9, n.y );
	col += vec3( 0.10 ) * smoothstep( 0.55, 1.0, q ) * smoothstep( 0.1, -0.8, n.y );
	// the glints of the light on it
	col += vec3( 0.85 ) * smoothstep( 0.20, 0.0, length( n - vec2( -0.38, 0.42 ) ) );
	col += vec3( 0.20 ) * smoothstep( 0.12, 0.0, length( n - vec2( 0.45, -0.50 ) ) );
	return col;
}

// draws a drop given by its middle, its radius and its shape over col
void PREFIX(addDrop)( inout vec3 col, vec2 p, vec4 drop, vec3 fog ) {
	if ( drop.z <= 0.0 )
		return;
	vec2 d = p - drop.xy;
	if ( abs( d.x ) > 2.0 * drop.z || abs( d.y ) > 2.0 * drop.z )
		return;
	float edge = 1.0 / ( PREFIX(size).y * drop.z );
	float q = PREFIX(radii)( d, drop.w, drop.z );
	if ( q > 1.0 + edge )
		return;
	col = mix( col, PREFIX(lens)( p, drop.xy, drop.z, drop.w, fog ), 1.0 - smoothstep( 1.0 - edge, 1.0 + edge, q ) );
}

// A thread of water: rv is the position across it in half widths, its half width, and how much of it
// is there. It bends the light sideways, and is dark on one side and bright on the other.
void PREFIX(addThread)( inout vec3 col, vec2 p, vec3 rv, float aspect ) {
	if ( rv.z <= 0.0 )
		return;
	float s = rv.x;
	float inside = 1.0 - smoothstep( 0.70, 1.0, abs( s ) );
	if ( inside <= 0.0 )
		return;
	// the water of a thread is thin: it bends the light little, however wide it is
	vec2 at = p + vec2( -s * min( rv.y, 0.006 ) * 2.5, 0.0 );
	// the glass is in front of the background which is out of focus: a thread shows it only a little sharper
	vec3 seen = mix( PREFIX(seen)( at ).rgb, INPUT2( vec2( clamp( at.x / aspect, 0.002, 0.998 ), clamp( at.y, 0.002, 0.998 ) ) ).rgb, 0.65 );
	vec3 line = seen * ( 0.92 - 0.50 * smoothstep( 0.35, 1.0, abs( s ) ) * ( 0.6 + 0.4 * s ) );
	line += vec3( 0.20 ) * smoothstep( 0.45, 0.0, abs( s + 0.45 ) );
	col = mix( col, line, inside * rv.z );
}

// the side to side wandering of a thread, as a function of the height
float PREFIX(meander)( float y, vec2 id, float amp ) {
	float f1 = 8.0 + 7.0 * PREFIX(hash)( id + vec2( 1.1, 2.2 ) );
	float f2 = 19.0 + 11.0 * PREFIX(hash)( id + vec2( 3.3, 4.4 ) );
	float f3 = 70.0 + 30.0 * PREFIX(hash)( id + vec2( 9.9, 1.7 ) );
	return amp * ( 0.60 * sin( y * f1 + 6.2831 * PREFIX(hash)( id + vec2( 5.5, 6.6 ) ) )
		+ 0.40 * sin( y * f2 + 6.2831 * PREFIX(hash)( id + vec2( 7.7, 8.8 ) ) )
		+ 0.22 * sin( y * f3 + 6.2831 * PREFIX(hash)( id + vec2( 2.9, 3.1 ) ) ) );
}

// The way a drop goes down, from 0 to 1 as u does: it never goes back, and its speed wanders a little
// around the mean, as the glass holds it here and there. f is the two frequencies and the two phases.
float PREFIX(wander)( float u, vec4 f ) {
	return u + 0.35 / f.x * ( cos( f.z ) - cos( f.x * u + f.z ) ) + 0.20 / f.y * ( cos( f.w ) - cos( f.y * u + f.w ) );
}

// The fall of a drop, from 0 to 1 as u does: it starts from rest, quickly reaches the speed that the
// weight allows against the rubbing on the glass, then slows down as the drop loses its water, until
// it stops. The speed is (1 - exp( -u / tau )) * ( 1 - c u ).
float PREFIX(fall)( float u ) {
	const float tau = 0.10, c = 0.85;
	float k = tau * ( 1.0 - tau * c );
	float s = u - 0.5 * c * u * u + tau * exp( -u / tau ) * ( 1.0 - tau * c - c * u ) - k;
	float s1 = 1.0 - 0.5 * c + tau * exp( -1.0 / tau ) * ( 1.0 - tau * c - c ) - k;
	return s / s1;
}

// One life of a drop in the column of p. A drop splashes on the glass, other drops fall on it and make
// it grow, by jumps, until it is heavy enough to fall. It falls, a little slower than it would free,
// and leaves behind a thread: the water it loses, as thick as the drop was where it passed. It stops,
// small. Other drops make it grow again, and it falls again, five times. Then it dries. A life is in
// one bucket of time (back = 0) and the end of it in the next one (back = 1). It gives the drop, the
// thread at p, and how much it wipes of the drops at rest.
float PREFIX(event)( vec2 p, float colw, float rbase, float seed, float back, out vec4 drop, out vec3 thread ) {
	drop = vec4( 0.0 );
	thread = vec3( 0.0 );
	float col = floor( p.x / colw );
	vec2 cid = vec2( col + seed * 37.0, 0.0 );
	// each column has its own rhythm, slow, and faster the more it rains
	float Pb = ( 18.0 + 14.0 * PREFIX(hash)( cid + vec2( 1.0, 5.0 ) ) ) / ( 0.4 + 1.6 * PREFIX(amount) );
	float P = Pb / max( PREFIX(speed), 0.02 );
	float tt = PREFIX(time) / P + PREFIX(hash)( cid + vec2( 2.0, 6.0 ) );
	float bk = floor( tt ) - back;
	float fr = tt - bk;
	vec2 id = vec2( cid.x, bk );
	// the more rain, the more drops fall: the more lives
	if ( fr > 1.30 || PREFIX(hash)( id + vec2( 3.7, 1.3 ) ) > PREFIX(amount) * 0.95 )
		return 0.0;
	float r0 = min( rbase * ( 0.65 + 0.7 * PREFIX(hash)( id + vec2( 9.1, 4.4 ) ) ) * PREFIX(dropsize), colw * 0.26 );
	float y0 = 0.55 + 0.45 * PREFIX(hash)( id + vec2( 4.4, 8.1 ) );
	float x0 = ( col + 0.5 + ( PREFIX(hash)( id + vec2( 2.2, 8.8 ) ) - 0.5 ) * 0.25 ) * colw;
	float amp = colw * 0.035;
	float xt = x0 + PREFIX(meander)( p.y, id, amp );
	float dry = 1.0 - smoothstep( 1.10, 1.25, fr );
	float width = 0.0;
	float along = 0.0;
	float cap = 1.0;
	float vis = 1.0;
	float thin = 1.0;

	// some drops fall in one go, to the bottom, without stopping
	bool runner = PREFIX(hash)( id + vec2( 7.7, 8.8 ) ) < PREFIX(runs);
	float yj = y0;
	float rprev = 0.3 * r0;
	float rcur = 0.0, ycur = y0, tail = 0.0;
	for ( int j = 0; j < 5; ++j ) {
		if ( runner && j > 0 )
			break;
		float fj = float( j );
		vec3 h = vec3( PREFIX(hash)( id + vec2( fj, 51.0 ) ), PREFIX(hash)( id + vec2( fj, 52.0 ) ), PREFIX(hash)( id + vec2( fj, 53.0 ) ) );
		float aj = 0.02 + 0.17 * fj;
		float bj = aj + 0.08 + 0.03 * h.x;
		float rj = r0 * ( 1.0 - 0.12 * fj ) * ( 0.90 + 0.20 * h.y );
		float Sj = runner ? yj + 0.08 : min( 0.06 + 0.16 * h.z, yj + 0.08 );
		// the heavier, the faster
		float Dj = clamp( Sj / ( 14.0 * PREFIX(fallspeed) * rj * Pb ), 0.004, 0.055 );
		float cj = bj + Dj;
		float rend = 0.45 * rj;
		float prog = 0.0;
		if ( fr >= aj ) {
			if ( fr < bj ) {
				// the drops which fall on it, one after the other
				float g = ( fr - aj ) / ( bj - aj ) * 4.0;
				float st = ( floor( g ) + smoothstep( 0.90, 1.0, fract( g ) ) ) / 4.0;
				rcur = mix( rprev, rj, st );
				ycur = yj;
				tail = 0.0;
			}
			else if ( fr < cj ) {
				vec4 wf = vec4( 6.2831 * ( 2.0 + 2.0 * PREFIX(hash)( id + vec2( fj, 13.1 ) ) ),
					6.2831 * ( 5.0 + 4.0 * PREFIX(hash)( id + vec2( fj, 14.1 ) ) ),
					6.2831 * PREFIX(hash)( id + vec2( fj, 15.1 ) ),
					6.2831 * PREFIX(hash)( id + vec2( fj, 16.1 ) ) );
				float u = ( fr - bj ) / Dj;
				prog = PREFIX(fall)( PREFIX(wander)( u, wf ) / PREFIX(wander)( 1.0, wf ) );
				rcur = rj * ( 1.0 - 0.55 * prog );
				ycur = yj - Sj * prog;
				tail = smoothstep( 0.0, 0.05, u );
			}
			else {
				prog = 1.0;
				rcur = rend;
				ycur = yj - Sj;
				tail = 0.0;
			}
			// the thread of this fall, from where it began to where the drop is now
			if ( prog > 0.0 && p.y <= yj && p.y >= yj - Sj * prog && ( j > 0 || p.y < y0 ) ) {
				float pp = ( yj - p.y ) / Sj;
				// the water of the thread runs down: it goes from the top to the bottom, in 1 to 3 s,
				// a little after the drop is gone
				float ef = clamp( ( fr - cj - ( 0.2 + 0.8 * PREFIX(hash)( id + vec2( fj, 61.0 ) ) ) / Pb )
					/ ( ( 1.0 + 2.0 * PREFIX(hash)( id + vec2( fj, 62.0 ) ) ) / Pb ), 0.0, 1.0 );
				vis = smoothstep( ef * 1.08 - 0.08, ef * 1.08, pp );
				// as the water runs down, the thread gets thinner, most at the top which empties first
				thin = ( 1.0 - 0.5 * ef ) * mix( 1.0, smoothstep( 0.0, 0.6, pp - ef ), min( ef * 4.0, 1.0 ) );
				// about as wide as the drop was there, which was getting smaller
				float wr = rj * ( 1.0 - 0.55 * pp );
				// the thread does not jump in width when the drop, grown again, starts to fall again
				if ( j > 0 )
					wr = mix( rprev, wr, smoothstep( 0.0, 0.25, pp ) );
				width = 0.85 * wr * ( 1.0 + 0.12 * sin( p.y * 53.0 + id.x ) * sin( p.y * 17.0 + id.y ) );
				along = 1.0;
				// the thread begins thin and rounded, where the drop began to fall
				if ( j == 0 ) {
					float tip = clamp( ( y0 - p.y ) / ( 3.0 * width ), 0.0, 1.0 );
					cap = sqrt( 1.0 - ( 1.0 - tip ) * ( 1.0 - tip ) );
				}
			}
		}
		yj -= Sj;
		rprev = rend;
	}
	// the splash, and the end: the drop dries
	rcur *= smoothstep( 0.02, 0.05, fr ) * ( 1.0 - smoothstep( 0.90, 1.05, fr ) );
	drop = vec4( x0 + PREFIX(meander)( ycur, id, amp ), ycur, rcur, PREFIX(shape)( tail, PREFIX(hash)( id + vec2( 1.9, 6.1 ) ) ) );

	if ( along <= 0.0 )
		return 0.0;
	width = max( max( width, 1.6 / PREFIX(size).y ) * cap * thin, 0.4 / PREFIX(size).y ) * ( 1.0 - 0.7 * smoothstep( 1.10, 1.25, fr ) );
	// no thread under the drop which is at its end
	along *= smoothstep( rcur * 0.4, rcur * 0.9, p.y - ycur );
	thread = vec3( ( p.x - xt ) / width, width, along * vis * dry * ( 0.25 + 0.75 * PREFIX(trails) ) );
	// the drops at rest which touch it are drawn in
	return ( 1.0 - smoothstep( width, width * 1.7, abs( p.x - xt ) ) ) * along * vis * dry;
}

// the drop of the cell of p, for the drops at rest and the droplets: it grows, stays, and dries
vec4 PREFIX(rest)( vec2 p, float cell, float rmin, float rmax, float seed, float chance, float scale, float wiped ) {
	vec2 id = floor( p / cell );
	if ( PREFIX(hash)( id + seed ) > chance )
		return vec4( 0.0 );
	float r = mix( rmin, rmax, PREFIX(hash)( id + vec2( 1.3, 7.1 ) + seed ) ) * scale;
	r = min( r, cell * 0.42 );
	// the place is the one of the full grown drop: the drop grows and dries in the same spot
	float full = r;
	float period = 25.0 + 40.0 * PREFIX(hash)( id + vec2( 5.5, 2.5 ) + seed );
	float life = fract( PREFIX(time) / period + PREFIX(hash)( id + vec2( 8.8, 3.3 ) + seed ) );
	r *= smoothstep( 0.0, 0.08, life ) * ( 1.0 - smoothstep( 0.50, 1.0, life ) );
	// the threads of water take them
	r *= 1.0 - smoothstep( 0.1, 0.6, wiped );
	vec2 off = vec2( PREFIX(hash)( id + vec2( 2.1, 9.9 ) + seed ), PREFIX(hash)( id + vec2( 6.6, 1.4 ) + seed ) ) - 0.5;
	return vec4( ( id + 0.5 ) * cell + off * ( cell - 2.0 * full ), r, PREFIX(shape)( 0.0, PREFIX(hash)( id + vec2( 3.9, 5.9 ) + seed ) ) );
}

vec4 FUNCNAME( vec2 tc ) {
	float aspect = PREFIX(size).x / PREFIX(size).y;
	vec2 p = vec2( tc.x * aspect, tc.y );
	vec4 blurred = INPUT2( tc );

	// the background out of focus, with a cold tint if wanted
	float lum = dot( blurred.rgb, vec3( 0.2126, 0.7152, 0.0722 ) );
	vec3 fog = mix( blurred.rgb, vec3( lum ), 0.10 );
	fog *= mix( vec3( 1.0 ), vec3( 0.82, 0.93, 1.06 ), PREFIX(tint) );

	// the drops which slide, with their threads
	vec4 dA0, dA1, dB0, dB1;
	vec3 tA0, tA1, tB0, tB1;
	float wipe = max(
		max( PREFIX(event)( p, 0.09, 0.022, 1.0, 0.0, dA0, tA0 ), PREFIX(event)( p, 0.09, 0.022, 1.0, 1.0, dA1, tA1 ) ),
		max( PREFIX(event)( p, 0.055, 0.012, 5.0, 0.0, dB0, tB0 ), PREFIX(event)( p, 0.055, 0.012, 5.0, 1.0, dB1, tB1 ) ) );

	vec3 col = fog;
	// the fine droplets, the drops at rest, the threads, then the sliding drops
	PREFIX(addDrop)( col, p, PREFIX(rest)( p, 0.017, 0.0020, 0.0045, 40.0, PREFIX(droplets) * 0.30, 1.0, wipe ), fog );
	PREFIX(addDrop)( col, p, PREFIX(rest)( p, 0.06, 0.006, 0.016, 70.0, 0.03 + 0.17 * PREFIX(amount), PREFIX(dropsize), wipe ), fog );
	PREFIX(addThread)( col, p, tB1, aspect );
	PREFIX(addThread)( col, p, tB0, aspect );
	PREFIX(addThread)( col, p, tA1, aspect );
	PREFIX(addThread)( col, p, tA0, aspect );
	PREFIX(addDrop)( col, p, dB0, fog );
	PREFIX(addDrop)( col, p, dB1, fog );
	PREFIX(addDrop)( col, p, dA0, fog );
	PREFIX(addDrop)( col, p, dA1, fog );
	return vec4( col, blurred.a );
}
