#include <math.h>
#include <string.h>
#include <unistd.h>

#include <QtGlobal>

#include "input/varispeed.h"

#define MICROSECOND 1000000.0



VarispeedReader::VarispeedReader()
	: clipForward( true ), t0( 0 ), rate( 48000 ), channels( 2 ), float32( true ), first( 0 ), emitted( 0 ), ready( false )
{
}



void VarispeedReader::reset( const SourceTiming &t, double firstPts, bool sourceForward, int r, int c, bool f32 )
{
	timing = t;
	rate = r;
	channels = c;
	float32 = f32;
	// the time of the clip at the first sample
	t0 = timing.map.timeOfSpan( timing.reversed ? timing.start + timing.length - firstPts : firstPts - timing.start );
	// the clip goes on in the direction of the file, unless it is reversed
	clipForward = sourceForward != timing.reversed;
	src.clear();
	first = 0;
	emitted = 0;
	ready = true;
}



static inline float cubic( float p0, float p1, float p2, float p3, float f )
{
	return 0.5f * ((2.0f * p1) + (-p0 + p2) * f + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * f * f + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * f * f * f);
}



void VarispeedReader::trim( double keepFrom )
{
	qint64 drop = (qint64)floor( keepFrom ) - first;
	if ( drop <= 0 )
		return;
	drop = qMin<qint64>( drop, src.size() / channels );
	src.erase( src.begin(), src.begin() + drop * channels );
	first += drop;
}



int VarispeedReader::read( uint8_t *dst, int nOut, const Pull &pull, const Ended &ended )
{
	if ( !ready )
		return 0;
	std::vector<uint8_t> raw;
	int bytes = float32 ? 4 : 2;
	int made = 0;
	bool over = false;
	double lastPos = 0;

	for ( int j = 0; j < nOut; ++j ) {
		qint64 e = emitted + j;
		double tau = (double)e * MICROSECOND / rate;
		double t = clipForward ? t0 + tau : t0 - tau;
		// where the sample comes from, in samples of the file from the first one
		double pos = (clipForward ? timing.map.span( t0, t ) : timing.map.span( t, t0 )) * rate / MICROSECOND;
		double speed = timing.map.speedAt( t );
		int sub = qMax( 1, (int)ceil( speed ) );
		double half = sub > 1 ? speed / 2.0 : 0.0;
		lastPos = pos;

		// the samples around it must be here
		qint64 need = (qint64)floor( pos + half ) + 3;
		while ( !over && first + (qint64)(src.size() / channels) < need ) {
			raw.resize( 4096 * channels * bytes );
			int n = pull( raw.data(), 4096 );
			if ( n > 0 ) {
				size_t at = src.size();
				src.resize( at + (size_t)n * channels );
				for ( int i = 0; i < n * channels; ++i ) {
					if ( float32 )
						src[at + i] = ((const float*)raw.data())[i];
					else
						src[at + i] = ((const int16_t*)raw.data())[i] / 32768.0f;
				}
			}
			else if ( ended() ) {
				// the last ones which came meanwhile
				n = pull( raw.data(), 4096 );
				if ( n <= 0 )
					over = true;
				else {
					size_t at = src.size();
					src.resize( at + (size_t)n * channels );
					for ( int i = 0; i < n * channels; ++i ) {
						if ( float32 )
							src[at + i] = ((const float*)raw.data())[i];
						else
							src[at + i] = ((const int16_t*)raw.data())[i] / 32768.0f;
					}
				}
			}
			else
				usleep( 1000 );
		}

		qint64 have = first + (qint64)(src.size() / channels);
		// what is past the end of the file is not there to be read
		if ( over && pos >= have - 1 ) {
			for ( int ch = 0; ch < channels; ++ch ) {
				if ( float32 )
					((float*)dst)[(size_t)j * channels + ch] = 0;
				else
					((int16_t*)dst)[(size_t)j * channels + ch] = 0;
			}
			continue;
		}
		++made;

		for ( int ch = 0; ch < channels; ++ch ) {
			double sum = 0;
			for ( int m = 0; m < sub; ++m ) {
				double p = sub > 1 ? pos + speed * ((m + 0.5) / sub - 0.5) : pos;
				qint64 i = (qint64)floor( p );
				float f = (float)(p - i);
				auto at = [&]( qint64 k ) {
					qint64 idx = qBound<qint64>( 0, k - first, (qint64)(src.size() / channels) - 1 );
					return src[(size_t)idx * channels + ch];
				};
				sum += cubic( at( i - 1 ), at( i ), at( i + 1 ), at( i + 2 ), f );
			}
			float v = (float)(sum / sub);
			if ( float32 )
				((float*)dst)[(size_t)j * channels + ch] = v;
			else
				((int16_t*)dst)[(size_t)j * channels + ch] = (int16_t)qBound( -32768.0f, v * 32768.0f, 32767.0f );
		}
	}
	emitted += nOut;
	// what lies before the next sample (and the room for the width of the longest speed) is not needed
	trim( lastPos - 16 );
	return made;
}
