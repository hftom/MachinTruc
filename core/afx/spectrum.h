#ifndef SPECTRUM_H
#define SPECTRUM_H

#include <math.h>
#include <complex>
#include <vector>



// Short time Fourier transform settings shared by the noise analysis and
// the noise reduction, which must measure spectra the same way.
namespace Spectrum
{
	enum { SIZE = 1024, HOP = 256, BINS = SIZE / 2 + 1 };

	typedef std::complex<float> Complex;

	// square root of a periodic Hann window
	inline float window( int i ) {
		// filled once, whatever the thread which comes first (a static is initialized once, the others wait for it)
		static const std::vector<float> w = []() {
			std::vector<float> v( SIZE );
			for ( int k = 0; k < SIZE; ++k )
				v[k] = sqrt( 0.5 - 0.5 * cos( 2.0 * M_PI * k / SIZE ) );
			return v;
		}();
		return w[i];
	}

	// in place radix 2 FFT of SIZE points, not normalized
	inline void fft( Complex *x, bool inverse ) {
		for ( int i = 1, j = 0; i < SIZE; ++i ) {
			int bit = SIZE >> 1;
			for ( ; j & bit; bit >>= 1 )
				j ^= bit;
			j |= bit;
			if ( i < j )
				std::swap( x[i], x[j] );
		}
		for ( int len = 2; len <= SIZE; len <<= 1 ) {
			double angle = (inverse ? 2.0 : -2.0) * M_PI / len;
			Complex step( cos( angle ), sin( angle ) );
			for ( int i = 0; i < SIZE; i += len ) {
				Complex w( 1.0f, 0.0f );
				for ( int j = 0; j < len / 2; ++j ) {
					Complex u = x[i + j], v = x[i + j + len / 2] * w;
					x[i + j] = u + v;
					x[i + j + len / 2] = u - v;
					w *= step;
				}
			}
		}
	}
}

#endif //SPECTRUM_H
