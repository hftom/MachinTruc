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

// The trail of a drop: it wipes the mist off the glass, and shows the picture as it is, sharp, in a clear strip
// (rv is the position across it in half widths, its half width, and how much of it is there). The edge is
// a little darker, where the mist is pushed aside. The mist comes back later, from the edges.
void PREFIX(addThread)( inout vec3 col, vec2 p, vec3 rv, float aspect ) {
	if ( rv.z <= 0.0 )
		return;
	float s = abs( rv.x );
	float inside = 1.0 - smoothstep( 0.72, 1.0, s );
	if ( inside <= 0.0 )
		return;
	vec3 clear = PREFIX(seen)( p ).rgb;
	clear *= 1.0 - 0.10 * smoothstep( 0.55, 0.95, s );
	col = mix( col, clear, inside * rv.z );
}

// the side to side wandering of a thread, as a function of the height
float PREFIX(meander)( float y, vec2 id, float amp ) {
	float f1 = 8.0 + 7.0 * PREFIX(hash)( id + vec2( 1.1, 2.2 ) );
	float f2 = 19.0 + 11.0 * PREFIX(hash)( id + vec2( 3.3, 4.4 ) );
	float f3 = 70.0 + 30.0 * PREFIX(hash)( id + vec2( 9.9, 1.7 ) );
	// some threads are almost straight, others wander; each leans its own way
	float wild = 0.15 + 1.9 * pow( PREFIX(hash)( id + vec2( 11.1, 12.2 ) ), 1.5 );
	float lean = ( PREFIX(hash)( id + vec2( 13.3, 14.4 ) ) - 0.5 ) * 0.9 * ( y - 0.5 );
	return amp * ( wild * ( 0.60 * sin( y * f1 + 6.2831 * PREFIX(hash)( id + vec2( 5.5, 6.6 ) ) )
		+ 0.40 * sin( y * f2 + 6.2831 * PREFIX(hash)( id + vec2( 7.7, 8.8 ) ) )
		+ 0.22 * sin( y * f3 + 6.2831 * PREFIX(hash)( id + vec2( 2.9, 3.1 ) ) ) ) + lean * 28.0 );
}

// A drop goes down without ever stopping, but at the end of a short fall: at the speed its weight allows
// against the rubbing on the glass, slowed by each drop it meets, which it takes along, and which turns it
// a little aside. meeting() gives the place in time of one of those meetings, how long it lasts, how much
// it slows the drop, and the side it turns it to.
vec4 PREFIX(meeting)( int k, vec2 id, float fj, float count ) {
	vec2 q = id + vec2( fj + float( k ), 0.0 );
	float h = PREFIX(hash)( q + vec2( 0.0, 31.0 + float( k ) ) );
	float h2 = PREFIX(hash)( q + vec2( 0.0, 41.0 + float( k ) ) );
	float h3 = PREFIX(hash)( q + vec2( 0.0, 47.0 + float( k ) ) );
	float h4 = PREFIX(hash)( q + vec2( 0.0, 59.0 + float( k ) ) );
	return vec4( ( float( k ) + 0.5 + ( h - 0.5 ) * 0.6 ) / count, 0.03 + 0.035 * h2, 0.55 + 0.30 * h3, ( h4 - 0.5 ) * 2.0 );
}

// the distance gone through at the time u (from 0 to 1) of a fall: the integral of the speed, which is 1
// but for the dips, bumps of cosine, of the meetings, of the start, and of the end of a short fall
float PREFIX(slowed)( float u, vec2 id, float fj, float count, float ends ) {
	float lost = 0.0;
	for ( int k = 0; k < 4; ++k ) {
		if ( float( k ) >= count )
			break;
		vec4 m = PREFIX(meeting)( k, id, fj, count );
		float x = clamp( ( u - m.x ) / m.y, -1.0, 1.0 );
		lost += m.z * m.y * ( 0.5 * ( x + sin( 3.14159 * x ) / 3.14159 ) + 0.5 );
	}
	float x1 = clamp( ( u - 1.0 ) / 0.12, -1.0, 0.0 );
	lost += ends * 0.7 * 0.12 * ( 0.5 * ( x1 + sin( 3.14159 * x1 ) / 3.14159 ) + 0.5 );
	float x0 = clamp( u / 0.10, 0.0, 1.0 );
	lost += 0.75 * 0.10 * ( 0.5 * ( x0 + sin( 3.14159 * x0 ) / 3.14159 ) );
	return u - lost;
}

// the same, as a share of the whole fall
float PREFIX(progress)( float u, vec2 id, float fj, float count, float ends ) {
	return clamp( PREFIX(slowed)( u, id, fj, count, ends ) / PREFIX(slowed)( 1.0, id, fj, count, ends ), 0.0, 1.0 );
}

// the shift to the side the meetings have left to a drop which has gone through a share of its fall
float PREFIX(aside)( float share, vec2 id, float fj, float count, float ends, float colw ) {
	float sum = 0.0;
	for ( int k = 0; k < 4; ++k ) {
		if ( float( k ) >= count )
			break;
		vec4 m = PREFIX(meeting)( k, id, fj, count );
		float at = PREFIX(progress)( m.x, id, fj, count, ends );
		sum += smoothstep( at - 0.02, at + 0.04, share ) * m.w * colw * 0.12;
	}
	return sum;
}

// One life of a drop in the column of p. A drop splashes on the glass, other drops fall on it and make
// it grow, by jumps, until it is heavy enough to fall. It falls, a little slower than it would free,
// and leaves behind a thread: the water it loses, as thick as the drop was where it passed. It stops,
// small. Other drops make it grow again, and it falls again, five times. Then it dries. A life is in
// one bucket of time (back = 0) and the end of it in the next one (back = 1). It gives the drop, the
// thread at p, and how much it wipes of the drops at rest.
float PREFIX(event)( vec2 p, float colw, float rbase, float seed, float back, out vec4 drop, out vec3 thread, out vec4 hit ) {
	drop = vec4( 0.0 );
	hit = vec4( 0.0 );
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
	float kx = 0.0;
	float dry = 1.0 - smoothstep( 1.10, 1.25, fr );
	float width = 0.0;
	float along = 0.0;
	float cap = 1.0;
	float vis = 1.0;
	float thin = 1.0;

	// some drops fall to the bottom, the others only a part of it
	bool runner = PREFIX(hash)( id + vec2( 7.7, 8.8 ) ) < PREFIX(runs);
	float yj = y0;
	float rprev = 0.3 * r0;
	float rcur = 0.0, ycur = y0, tail = 0.0;
	float share = 0.0, count = 2.0, ends = 0.0;
	for ( int j = 0; j < 5; ++j ) {
		if ( j > 0 )
			break;
		float fj = float( j );
		vec3 h = vec3( PREFIX(hash)( id + vec2( fj, 51.0 ) ), PREFIX(hash)( id + vec2( fj, 52.0 ) ), PREFIX(hash)( id + vec2( fj, 53.0 ) ) );
		float aj = 0.02 + 0.17 * fj;
		float bj = aj + 0.08 + 0.03 * h.x;
		float rj = r0 * ( 1.0 - 0.12 * fj ) * ( 0.90 + 0.20 * h.y );
		float Sj = runner ? yj + 0.08 : min( 0.30 + 0.45 * h.z, yj + 0.08 );
		ends = runner ? 0.0 : 1.0;
		count = 2.0 + floor( 3.0 * PREFIX(hash)( id + vec2( fj, 54.0 ) ) );
		// a drop crosses the screen in 4 or 5 seconds
		float Tj = Sj / ( 0.22 * PREFIX(fallspeed) * ( 0.8 + 0.4 * h.y ) );
		float Dj = clamp( Tj / P, 0.01, 0.9 );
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
				float u = ( fr - bj ) / Dj;
				prog = PREFIX(progress)( u, id, fj, count, ends );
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
				kx = PREFIX(aside)( pp, id, fj, count, ends, colw );
				// how long ago the drop wiped this place: the mist comes back, from the edges toward the middle
				float age = ( prog - pp ) * Tj + max( fr - cj, 0.0 ) * P;
				float back = clamp( age / ( 7.0 + 6.0 * PREFIX(hash)( id + vec2( fj, 62.0 ) ) ), 0.0, 1.0 );
				vis = 1.0 - smoothstep( 0.75, 1.0, back );
				thin = pow( 1.0 - back, 0.6 );
				// as wide as the drop was there, which was getting smaller
				float wr = rj * ( 1.0 - 0.55 * pp );
				float thick = 0.75 + 0.45 * PREFIX(hash)( id + vec2( fj, 71.0 ) );
				float swell = 0.05 + 0.15 * PREFIX(hash)( id + vec2( fj, 72.0 ) );
				float m = sin( p.y * ( 25.0 + 45.0 * PREFIX(hash)( id + vec2( fj, 73.0 ) ) ) + 6.2831 * PREFIX(hash)( id + vec2( fj, 74.0 ) ) )
					* sin( p.y * ( 8.0 + 14.0 * PREFIX(hash)( id + vec2( fj, 75.0 ) ) ) + 6.2831 * PREFIX(hash)( id + vec2( fj, 76.0 ) ) );
				width = 0.95 * wr * thick * ( 1.0 + swell * m );
				along = 0.9 + 0.1 * PREFIX(hash)( id + vec2( fj, 77.0 ) );
				// the thread begins thin and rounded, where the drop began to fall
				if ( j == 0 ) {
					float tip = clamp( ( y0 - p.y ) / ( 3.0 * width ), 0.0, 1.0 );
					cap = sqrt( 1.0 - ( 1.0 - tip ) * ( 1.0 - tip ) );
				}
			}
		}
		share = prog;
		// the drops it will meet are on the glass before: the one closest to this place is given back, and it
		// is taken in when the falling drop touches it, which then grows
		float absorbed = 0.0;
		float rdrop = rj * ( 1.0 - 0.55 * prog );
		float best = 1.0;
		for ( int k = 0; k < 4; ++k ) {
			if ( float( k ) >= count )
				break;
			vec4 m = PREFIX(meeting)( k, id, fj, count );
			float at = PREFIX(progress)( m.x, id, fj, count, ends );
			float rk = rj * ( 0.22 + 0.20 * PREFIX(hash)( id + vec2( float( k ), 63.0 ) ) ) * ( 1.0 - 0.55 * at );
			float atc = at - ( rk + rj * ( 1.0 - 0.55 * at ) ) / Sj;
			absorbed += 0.10 * rj * smoothstep( atc, at, prog );
			float yk = yj - Sj * at;
			if ( abs( p.y - yk ) < best && fr < cj ) {
				best = abs( p.y - yk );
				float xk = x0 + PREFIX(meander)( yk, id, amp ) + PREFIX(aside)( atc - 0.01, id, fj, count, ends, colw );
				float rt = rk * ( 1.0 - smoothstep( atc, at, prog ) ) * smoothstep( 0.0, 0.05, fr );
				hit = vec4( xk, yk, rt, PREFIX(shape)( 0.0, PREFIX(hash)( id + vec2( float( k ), 65.0 ) ) ) );
			}
		}
		rcur += absorbed * step( bj, fr );
		yj -= Sj;
		rprev = rend;
	}
	// the splash, and the end: the drop dries
	rcur *= smoothstep( 0.02, 0.05, fr ) * ( 1.0 - smoothstep( 0.90, 1.05, fr ) );
	drop = vec4( x0 + PREFIX(meander)( ycur, id, amp ) + PREFIX(aside)( share, id, 0.0, count, ends, colw ), ycur, rcur, PREFIX(shape)( tail, PREFIX(hash)( id + vec2( 1.9, 6.1 ) ) ) );

	if ( along <= 0.0 )
		return 0.0;
	width = max( max( width, 1.6 / PREFIX(size).y ) * cap * thin, 0.4 / PREFIX(size).y ) * ( 1.0 - 0.7 * smoothstep( 1.10, 1.25, fr ) );
	// no thread under the drop which is at its end
	along *= smoothstep( rcur * 0.4, rcur * 0.9, p.y - ycur );
	float xt = x0 + PREFIX(meander)( p.y, id, amp ) + kx;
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
	vec4 dA0, dA1, dB0, dB1, hA0, hA1, hB0, hB1;
	vec3 tA0, tA1, tB0, tB1;
	float wipe = max(
		max( PREFIX(event)( p, 0.09, 0.022, 1.0, 0.0, dA0, tA0, hA0 ), PREFIX(event)( p, 0.09, 0.022, 1.0, 1.0, dA1, tA1, hA1 ) ),
		max( PREFIX(event)( p, 0.055, 0.012, 5.0, 0.0, dB0, tB0, hB0 ), PREFIX(event)( p, 0.055, 0.012, 5.0, 1.0, dB1, tB1, hB1 ) ) );

	vec3 col = fog;
	// the fine droplets, the drops at rest, the threads, then the sliding drops
	PREFIX(addDrop)( col, p, PREFIX(rest)( p, 0.017, 0.0020, 0.0045, 40.0, PREFIX(droplets) * 0.30, 1.0, wipe ), fog );
	PREFIX(addDrop)( col, p, PREFIX(rest)( p, 0.06, 0.006, 0.016, 70.0, 0.03 + 0.17 * PREFIX(amount), PREFIX(dropsize), wipe ), fog );
	PREFIX(addThread)( col, p, tB1, aspect );
	PREFIX(addThread)( col, p, tB0, aspect );
	PREFIX(addThread)( col, p, tA1, aspect );
	PREFIX(addThread)( col, p, tA0, aspect );
	// the drops the sliding ones will meet
	PREFIX(addDrop)( col, p, hB0, fog );
	PREFIX(addDrop)( col, p, hB1, fog );
	PREFIX(addDrop)( col, p, hA0, fog );
	PREFIX(addDrop)( col, p, hA1, fog );
	PREFIX(addDrop)( col, p, dB0, fog );
	PREFIX(addDrop)( col, p, dB1, fog );
	PREFIX(addDrop)( col, p, dA0, fog );
	PREFIX(addDrop)( col, p, dA1, fog );
	return vec4( col, blurred.a );
}
