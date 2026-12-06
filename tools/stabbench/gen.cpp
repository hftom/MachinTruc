// gen scene.raw sw sh nscene vw vh nframes fps drift jitter rot scale noise seed out.raw truth.txt [objects]
// scene.raw: gray 8-bit frames of sw x sh; nscene frames (1 = a still scene). Output: frames of vw x vh.
#include "common.h"
int main( int argc, char **argv )
{
	if ( argc < 16 ) { fprintf( stderr, "usage\n" ); return 1; }
	int sw = atoi( argv[2] ), sh = atoi( argv[3] ), ns = atoi( argv[4] ), vw = atoi( argv[5] ), vh = atoi( argv[6] ), n = atoi( argv[7] );
	PathSpec ps = { atof( argv[9] ), atof( argv[10] ), atof( argv[11] ), atof( argv[12] ), atof( argv[8] ) };
	double noise = atof( argv[13] ); unsigned seed = atoi( argv[14] );
	int objects = argc > 17 ? atoi( argv[17] ) : 0;
	FILE *in = fopen( argv[1], "rb" ); if ( !in ) return 2;
	std::vector<uint8_t> raw( (size_t)sw * sh * ns ); if ( fread( raw.data(), 1, raw.size(), in ) != raw.size() ) return 3; fclose( in );
	std::vector<Pose> wanted, shake; makePath( n, ps, seed, wanted, shake );
	FILE *out = fopen( argv[15], "wb" ), *truth = fopen( argv[16], "w" );
	std::vector<float> scene( (size_t)sw * sh ), view( (size_t)vw * vh );
	std::mt19937 rn( seed + 77 ); std::normal_distribution<float> nd( 0, 1 );
	std::vector<uint8_t> frame( (size_t)vw * vh );
	for ( int i = 0; i < n; ++i ) {
		const uint8_t *src = raw.data() + (size_t)sw * sh * ( ns > 1 ? std::min( i, ns - 1 ) : 0 );
		for ( size_t k = 0; k < scene.size(); ++k ) scene[k] = src[k];
		Pose p = compose( wanted[i], shake[i] );
		renderViewport( scene.data(), sw, sh, vw, vh, p, view.data() );
		// moving textured blocks, in the picture, so unrelated to the camera: the motion to ignore
		for ( int o = 0; o < objects; ++o ) {
			double t = i / ps.fps, ox = vw * ( 0.3 + 0.4 * o / std::max( objects, 1 ) ) + 140 * sin( 0.6 * t + o ), oy = vh * 0.5 + 90 * cos( 0.5 * t + 2 * o );
			int bw = 150, bh = 110;
			for ( int y = 0; y < bh; ++y ) for ( int x = 0; x < bw; ++x ) {
				int xx = (int)ox + x - bw / 2, yy = (int)oy + y - bh / 2;
				if ( xx < 0 || yy < 0 || xx >= vw || yy >= vh ) continue;
				// a texture moving with the block
				view[(size_t)yy * vw + xx] = 128 + 100 * sin( 0.35 * ( x + 3 * o ) + 0.5 * t ) * cos( 0.27 * y ) + 20 * sin( 1.9 * x * 0.37 + y * 0.8 );
			}
		}
		for ( size_t k = 0; k < frame.size(); ++k ) {
			float v = view[k] + noise * nd( rn );
			frame[k] = (uint8_t)std::min( 255.f, std::max( 0.f, v + 0.5f ) );
		}
		fwrite( frame.data(), 1, frame.size(), out );
		fprintf( truth, "%.6f %.6f %.8f %.8f %.6f %.6f %.8f %.8f\n", p.tx, p.ty, p.theta, p.scale, wanted[i].tx, wanted[i].ty, wanted[i].theta, wanted[i].scale );
	}
	fclose( out ); fclose( truth );
	return 0;
}
