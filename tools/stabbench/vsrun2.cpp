// vsrun2 frames.raw w h n fps out.txt w1 w2 ... : estimates, then the transforms for each smoothing window (seconds)
extern "C" {
#include "vidstab.h"
}
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <chrono>
int main( int argc, char **argv )
{
	int w = atoi( argv[2] ), h = atoi( argv[3] ), n = atoi( argv[4] ); double fps = atof( argv[5] );
	FILE *in = fopen( argv[1], "rb" ); FILE *out = fopen( argv[6], "w" );
	std::vector<double> wins; for ( int i = 7; i < argc; ++i ) wins.push_back( atof( argv[i] ) );
	std::vector<unsigned char> yuv( w * h * 3 / 2, 128 ), gray( w * h );
	VSMotionDetect md; VSMotionDetectConfig conf = vsMotionDetectGetDefaultConfig( "detect" );
	conf.shakiness = 10; conf.accuracy = 15;
	VSFrameInfo fi; vsFrameInfoInit( &fi, w, h, PF_YUV420P ); vsMotionDetectInit( &md, &conf, &fi );
	VSTransformData data; VSTransformConfig config = vsTransformGetDefaultConfig( "stabilize" );
	VSFrameInfo a, b; vsFrameInfoInit( &a, w, h, PF_YUV420P ); vsFrameInfoInit( &b, w, h, PF_YUV420P );
	vsTransformDataInit( &data, &config, &a, &b );
	std::vector<VSTransform> rel; double total = 0;
	for ( int i = 0; i < n; ++i ) {
		if ( fread( gray.data(), 1, w * h, in ) != (size_t)w * h ) break;
		std::copy( gray.begin(), gray.end(), yuv.begin() );
		LocalMotions lm; VSFrame vf; vsFrameFillFromBuffer( &vf, yuv.data(), &md.fi );
		auto t0 = std::chrono::steady_clock::now();
		vsMotionDetection( &md, &lm, &vf );
		rel.push_back( vsMotionsToTransform( &data, &lm, 0 ) );
		total += std::chrono::duration<double>( std::chrono::steady_clock::now() - t0 ).count();
		vs_vector_del( &lm );
	}
	fprintf( stderr, "vidstab: %zu frames, %.1f ms per frame\n", rel.size(), 1000 * total / rel.size() );
	size_t N = rel.size();
	std::vector< std::vector<VSTransform> > res;
	for ( double win : wins ) {
		VSTransformData d2; VSTransformConfig c2 = vsTransformGetDefaultConfig( "stabilize" );
		c2.smoothing = (int)( win * fps + 1e-3 ); if ( c2.smoothing < 1 ) c2.smoothing = 1; c2.optZoom = 2; c2.zoomSpeed = 6.0 / fps;
		vsTransformDataInit( &d2, &c2, &a, &b );
		VSTransformations tr; vsTransformationsInit( &tr );
		tr.ts = (VSTransform*)vs_zalloc( sizeof( VSTransform ) * N ); tr.len = N;
		for ( size_t i = 0; i < N; ++i ) { tr.ts[i].x = rel[i].x; tr.ts[i].y = rel[i].y; tr.ts[i].alpha = rel[i].alpha; }
		vsPreprocessTransforms( &d2, &tr );
		res.push_back( std::vector<VSTransform>( tr.ts, tr.ts + N ) );
		vsTransformDataCleanup( &d2 ); vsTransformationsCleanup( &tr );
	}
	for ( size_t i = 0; i < N; ++i ) {
		fprintf( out, "%.6f %.6f %.8f", rel[i].x, rel[i].y, rel[i].alpha );
		for ( auto &r : res ) fprintf( out, " %.6f %.6f %.8f %.6f", r[i].x, r[i].y, r[i].alpha, r[i].zoom );
		fprintf( out, "\n" );
	}
	fclose( out ); return 0;
}
