#ifndef VARISPEED_H
#define VARISPEED_H

#include <stdint.h>
#include <QtGlobal>
#include <functional>
#include <vector>

#include "engine/timemap.h"



// The sound of a clip which goes at a speed which changes: the samples of the file, at
// their own speed, are read at the speed which the clip has where they are. As a tape would
// be, the pitch follows the speed. A sample of the output is made from the ones of the file
// around the place which it comes from (a cubic curve), and from the ones along the way
// when that is more than a sample, so that a fast part does not alias.
//
// The samples of the file come in the order in which they are played: those of a clip
// which is played backward, or reversed, are already turned.
class VarispeedReader
{
public:
	VarispeedReader();

	// firstPts: where in the file the first sample which will be given is (see SourceTiming);
	// sourceForward: the file is read from its start to its end.
	void reset( const SourceTiming &timing, double firstPts, bool sourceForward, int rate, int channels, bool float32 );

	// gives some of the samples of the file, at most max, 0 if there are none for now
	typedef std::function<int( uint8_t *dst, int max )> Pull;
	// the file has no more
	typedef std::function<bool()> Ended;

	// Makes nOut samples, waiting for what it needs of the file. If the file ends, the rest is silence; the
	// result is the number of samples which come from it (0: nothing is left).
	int read( uint8_t *dst, int nOut, const Pull &pull, const Ended &ended );

private:
	void trim( double keepFrom );

	SourceTiming timing;
	bool clipForward;
	double t0;
	int rate, channels;
	bool float32;
	// the samples of the file, interleaved, from the sample number `first` of it
	std::vector<float> src;
	qint64 first;
	// the samples made so far
	qint64 emitted;
	bool ready;
};

#endif // VARISPEED_H
