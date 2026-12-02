#ifndef AUDIOSTATE_H
#define AUDIOSTATE_H

#include <math.h>

#include <QList>



// Some audio processors need to remember what they did on the previous chunk.
// Chunks of a same stream have consecutive timestamps (forward or backward).
// A filter instance can be shared by several streams, hence the list.
template <class T>
class AudioStates
{
public:
	// pts and duration in microseconds. Returns a new T after a seek.
	T* get( double pts, double duration ) {
		int i;
		for ( i = 0; i < entries.count(); ++i ) {
			if ( fabs( fabs( pts - entries[i].pts ) - duration ) < duration / 2.0 )
				break;
		}
		Entry e;
		if ( i < entries.count() )
			e = entries.takeAt( i );
		else if ( entries.count() >= 8 )
			entries.removeLast();
		e.pts = pts;
		// most recently used first, but keep the order of simultaneous streams
		int j = 0;
		while ( j < entries.count() && entries[j].pts == pts )
			++j;
		entries.insert( j, e );
		return &entries[j].state;
	}

private:
	struct Entry {
		double pts;
		T state;
	};
	QList<Entry> entries;
};

#endif //AUDIOSTATE_H
