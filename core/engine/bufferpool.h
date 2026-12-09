#ifndef BUFFERPOOL_H
#define BUFFERPOOL_H

#include <stdint.h>
#include <math.h>

#include <QList>
#include <vector>

#include <QMutex>
#include <QTime>



/* We now allocate chunks that are stored in pools.
 * A Buffer then gets assigned a set of contiguous chunk's slices.
 * Each chunk is made of 128 slices, and we have 3 pools of
 * different slice size : 10K, 100K and 1M.
 * This reduces memory fragmentation better than malloc/free
 * while allowing a better reusability than non sliced pools.
 * We haven't observed any significant slowdown, 
 * even on an old Celeron M 430 laptop.
 * 
 * At that time, unused chunks are not freed.
 * */


class MemChunk;
class BufferPool;

class Buffer
{
public:
	uint8_t* data() {
		return buf;
	}
	
private:
	friend class BufferPool;
	friend class MemChunk;
	explicit Buffer( uint8_t *b, int cpos, int ns, MemChunk *mchunk )
		: posInChunk(cpos),
		numSlices( ns ),
		buf(b),
		chunk(mchunk),
		refCount(1),
		sanitizedSize(0) {
	}
	~Buffer() {
	}
	void use() {
		++refCount;
	}
	bool release() {
		return --refCount == 0;
	}

	int posInChunk;
	int numSlices;
	uint8_t *buf;
	MemChunk *chunk;
	int refCount;
	// the size asked, kept where each buffer is a memory of its own (address sanitizer)
	int sanitizedSize;
};



class MemChunk
{
public:
	// a chunk of 128 slices, or of what a request bigger than that needs
	MemChunk( int ssize, int nslices = 128 ) : sliceSize(ssize), freeSlices(nslices), totalSlices(nslices), used(nslices, 0) {
		buf = (uint8_t*)malloc( (size_t)nslices * sliceSize );
	}
	~MemChunk() {
		free( buf );
	}
	Buffer *getBuffer( int size ) {
		int i, j;
		// whole slices, in integers: a float is wrong above 16 MiB
		int n = qMax( 1, (int)(((qint64)size + sliceSize - 1) / sliceSize) );
		if ( n > freeSlices )
			return NULL;

		for ( i = 0; i < totalSlices - n + 1; ++i ) {
			if ( !used[i] ) {
				bool u = false;
				for ( j = 1; j < n; ++j ) {
					if ( used[i + j] ) {
						u = true;
						break;
					}
				}
				if ( !u ) {
					for ( j = 0; j < n; ++j )
						used[i + j] = 1;
					freeSlices -= n;
					return new Buffer( buf + (i * sliceSize), i, n, this );
				}
			}
		}
		return NULL;
	}
	void release( Buffer *buffer ) {
		for ( int j = 0; j < buffer->numSlices; ++j )
			used[buffer->posInChunk + j] = 0;
		freeSlices += buffer->numSlices;
	}
	
	uint8_t *buf;
	int sliceSize;
	int freeSlices;
	int totalSlices;
	std::vector<char> used;
};



class BufferPool
{
public:
	BufferPool();
	~BufferPool();
	
	Buffer* getBuffer( int size );
	Buffer* newChunkBuffer( int list, int sliceSize, int size );
	Buffer* enlargeBuffer( Buffer *buf, int size );
	void releaseBuffer( Buffer *buf );
	void useBuffer( Buffer *buf );
	
	static BufferPool* globalInstance();
	
//private:
	QList<MemChunk*>* chunkList[3];
	QMutex mutex;
};

#endif // BUFFERPOOL_H
