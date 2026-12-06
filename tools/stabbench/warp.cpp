// warp W H est.txt col mode < rgb24 > rgb24 : applies the transforms of a stabilization (x y alpha zoom% from column col)
// as the shader does. mode 0: bilinear, 1: bicubic (Catmull-Rom).
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <algorithm>
static inline double cr(double f,int k){ double f2=f*f,f3=f2*f; switch(k){case 0:return -0.5*f3+f2-0.5*f;case 1:return 1.5*f3-2.5*f2+1;case 2:return -1.5*f3+2*f2+0.5*f;default:return 0.5*f3-0.5*f2;} }
int main( int argc, char **argv )
{
	int W = atoi( argv[1] ), H = atoi( argv[2] ), col = atoi( argv[4] ), mode = atoi( argv[5] );
	std::vector<double> tx, ty, ta, tz;
	{ FILE *f = fopen( argv[3], "r" ); char line[4096];
	  while ( fgets( line, sizeof line, f ) ) { std::vector<double> v; char *p = line; char *e;
		for ( ;; ) { double d = strtod( p, &e ); if ( e == p ) break; v.push_back( d ); p = e; }
		tx.push_back( v[col] ); ty.push_back( v[col + 1] ); ta.push_back( v[col + 2] ); tz.push_back( v[col + 3] ); } fclose( f ); }
	std::vector<unsigned char> in( (size_t)W * H * 3 ), out( (size_t)W * H * 3 );
	for ( size_t i = 0; fread( in.data(), 1, in.size(), stdin ) == in.size(); ++i ) {
		size_t k = std::min( i, tx.size() - 1 );
		double zz = 1.0 - tz[k] / 100.0, c = cos( ta[k] ), s = sin( ta[k] );
		#pragma omp parallel for
		for ( int y = 0; y < H; ++y ) {
			for ( int x = 0; x < W; ++x ) {
				double ux = ( x + 0.5 - W / 2.0 ) * zz, uy = ( y + 0.5 - H / 2.0 ) * zz;
				double sx = W / 2.0 + ( ux * c - uy * s ) - tx[k] - 0.5, sy = H / 2.0 + ( ux * s + uy * c ) - ty[k] - 0.5;
				int bx = (int)floor( sx ), by = (int)floor( sy ); double fx = sx - bx, fy = sy - by;
				for ( int ch = 0; ch < 3; ++ch ) {
					auto g = [&]( int xx, int yy ) { xx = std::min( std::max( xx, 0 ), W - 1 ); yy = std::min( std::max( yy, 0 ), H - 1 ); return (double)in[( (size_t)yy * W + xx ) * 3 + ch]; };
					double v;
					if ( mode == 0 ) v = ( g( bx, by ) * ( 1 - fx ) + g( bx + 1, by ) * fx ) * ( 1 - fy ) + ( g( bx, by + 1 ) * ( 1 - fx ) + g( bx + 1, by + 1 ) * fx ) * fy;
					else { v = 0; for ( int j = 0; j < 4; ++j ) { double r = 0; for ( int ii = 0; ii < 4; ++ii ) r += cr( fx, ii ) * g( bx - 1 + ii, by - 1 + j ); v += cr( fy, j ) * r; } }
					out[( (size_t)y * W + x ) * 3 + ch] = (unsigned char)std::min( 255.0, std::max( 0.0, v + 0.5 ) );
				}
			}
		}
		fwrite( out.data(), 1, out.size(), stdout );
	}
	return 0;
}
