// vsrun frames.raw w h n fps out.txt [shakiness accuracy]: the embedded vidstab as MachinTruc uses it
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
	int shak = argc > 7 ? atoi( argv[7] ) : 10, acc = argc > 8 ? atoi( argv[8] ) : 15;
	FILE *in = fopen( argv[1], "rb" ); FILE *out = fopen( argv[6], "w" );
	std::vector<unsigned char> yuv( w * h * 3 / 2, 128 ), gray( w * h );
	VSMotionDetect md; VSMotionDetectConfig conf = vsMotionDetectGetDefaultConfig( "detect" );
	conf.shakiness = shak; conf.accuracy = acc;
	VSFrameInfo fi; vsFrameInfoInit( &fi, w, h, PF_YUV420P );
	vsMotionDetectInit( &md, &conf, &fi );
	VSTransformData data; VSTransformConfig config = vsTransformGetDefaultConfig( "stabilize" );
	config.smoothing = fps / 2; config.optZoom = 2; config.zoomSpeed = 6.0 / fps;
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
	VSTransformations tr; vsTransformationsInit( &tr );
	tr.ts = (VSTransform*)vs_malloc( sizeof( VSTransform ) * rel.size() ); tr.len = rel.size();
	for ( size_t i = 0; i < rel.size(); ++i ) tr.ts[i] = rel[i];
	vsPreprocessTransforms( &data, &tr );
	for ( size_t i = 0; i < rel.size(); ++i )
		fprintf( out, "%.6f %.6f %.8f %d %.6f %.6f %.8f %.6f\n", rel[i].x, rel[i].y, rel[i].alpha, rel[i].extra, tr.ts[i].x, tr.ts[i].y, tr.ts[i].alpha, tr.ts[i].zoom );
	fclose( out );
	return 0;
}
