// Shared helpers of the stabilization bench: synthetic camera paths with a known truth
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include <random>
#include <algorithm>

struct Pose { double tx, ty, theta, scale; };   // camera pose over the scene

// 1D noise band-limited to about [f0, f1] Hz, deterministic
struct Band {
	std::vector<double> a, f, ph;
	Band( std::mt19937 &r, double f0, double f1, int n = 12 ) {
		std::uniform_real_distribution<double> uf( f0, f1 ), up( 0, 2 * M_PI );
		for ( int i = 0; i < n; ++i ) { f.push_back( uf( r ) ); ph.push_back( up( r ) ); a.push_back( 1.0 ); }
		double s = 0; for ( double x : a ) s += x * x;
		for ( double &x : a ) x /= sqrt( s / 2 );   // unit rms
	}
	double at( double t ) const { double v = 0; for ( size_t i = 0; i < a.size(); ++i ) v += a[i] * sin( 2 * M_PI * f[i] * t + ph[i] ); return v; }
};

struct PathSpec { double driftPx, jitterPx, jitterRotDeg, jitterScalePct, fps; };

// the intended camera path (slow) and the shake (fast) of each frame.
// drift >= 1000: a scripted path (holds and pans with eased starts), the shake having
// a low frequency part too, as a hand has.
static inline double ease( double u ) { u = std::min( std::max( u, 0.0 ), 1.0 ); return 0.5 - 0.5 * cos( M_PI * u ); }
static inline double keyed( double t, const double *k, int n )   // k: t0,v0,t1,v1...
{
	if ( t <= k[0] ) return k[1];
	for ( int i = 0; i + 1 < n; ++i )
		if ( t < k[2 * i + 2] ) return k[2 * i + 1] + ( k[2 * i + 3] - k[2 * i + 1] ) * ease( ( t - k[2 * i] ) / ( k[2 * i + 2] - k[2 * i] ) );
	return k[2 * n - 1];
}
static inline void makePath( int n, const PathSpec &s, unsigned seed, std::vector<Pose> &wanted, std::vector<Pose> &shake )
{
	std::mt19937 r( seed );
	Band dx( r, 0.05, 0.4 ), dy( r, 0.05, 0.4 ), jx( r, 1.0, 9.0 ), jy( r, 1.0, 9.0 ), jr( r, 1.0, 7.0 ), js( r, 1.0, 5.0 );
	Band lx( r, 0.15, 1.0 ), ly( r, 0.15, 1.0 ), lr( r, 0.15, 1.0 );
	// drift >= 2000: no intended motion (the footage has its own), only the shake, slow part included
	bool noWanted = s.driftPx >= 2000;
	bool scripted = s.driftPx >= 1000;
	double amp = noWanted ? 0 : ( scripted ? s.driftPx - 1000 : s.driftPx );
	const double kx[] = { 0, 0, 3, 0, 5.5, 1.0, 12, 1.0, 14, -0.25, 40, -0.25 };
	const double ky[] = { 0, 0, 6, 0, 9, 0.35, 40, 0.35 };
	wanted.resize( n ); shake.resize( n );
	for ( int i = 0; i < n; ++i ) {
		double t = i / s.fps;
		if ( noWanted ) wanted[i] = { 0, 0, 0, 1 };
		else if ( scripted ) wanted[i] = { amp * keyed( t, kx, 6 ), amp * keyed( t, ky, 4 ), 0, 1 };
		else wanted[i] = { amp * dx.at( t ), amp * 0.6 * dy.at( t ), 0, 1 };
		shake[i] = { s.jitterPx * jx.at( t ), s.jitterPx * jy.at( t ), s.jitterRotDeg * M_PI / 180 * jr.at( t ), 1 + s.jitterScalePct / 100 * js.at( t ) };
		if ( scripted ) {   // the slow tremor of a hand
			shake[i].tx += 0.9 * s.jitterPx * lx.at( t ); shake[i].ty += 0.9 * s.jitterPx * ly.at( t );
			shake[i].theta += 0.8 * s.jitterRotDeg * M_PI / 180 * lr.at( t );
		}
	}
}

// bilinear sample of a gray float image, borders replicated
static inline float sampleBilinear( const float *img, int w, int h, double x, double y )
{
	x = std::min( std::max( x, 0.0 ), w - 1.001 ); y = std::min( std::max( y, 0.0 ), h - 1.001 );
	int x0 = (int)x, y0 = (int)y; double fx = x - x0, fy = y - y0;
	const float *p = img + (size_t)y0 * w + x0;
	return (float)( ( p[0] * ( 1 - fx ) + p[1] * fx ) * ( 1 - fy ) + ( p[w] * ( 1 - fx ) + p[w + 1] * fx ) * fy );
}

// the viewport (vw x vh) of the scene (sw x sh) under a pose
static inline void renderViewport( const float *scene, int sw, int sh, int vw, int vh, const Pose &p, float *out )
{
	double c = cos( p.theta ), s = sin( p.theta );
	for ( int y = 0; y < vh; ++y ) {
		for ( int x = 0; x < vw; ++x ) {
			double px = x - vw / 2.0 + 0.5, py = y - vh / 2.0 + 0.5;
			double qx = p.scale * ( c * px - s * py ) + p.tx + sw / 2.0;
			double qy = p.scale * ( s * px + c * py ) + p.ty + sh / 2.0;
			out[(size_t)y * vw + x] = sampleBilinear( scene, sw, sh, qx - 0.5, qy - 0.5 );
		}
	}
}

// pose of a frame: the intended path plus the shake
static inline Pose compose( const Pose &w, const Pose &s ) { return { w.tx + s.tx, w.ty + s.ty, w.theta + s.theta, w.scale * s.scale }; }
