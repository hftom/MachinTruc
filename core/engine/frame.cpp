// kate: tab-indent on; indent-width 4; mixedindent off; indent-mode cstyle; remove-trailing-space on;

#include <stdio.h>
#include <string.h>

#include "frame.h"



Frame::Frame( MQueue<Frame*> *origin )
	: audioReversed( false ),
	mmi( 0 ),
	sample( NULL ),
	isDuplicate( false ),
	editing( false ),
	flowWeight( 0 ),
	flowA( 0 ),
	blendPts( 0 ),
	blendWeight( 0 ),
	flowB( 0 ),
	pType( Frame::NONE ),
	fb( NULL ),
	pb( NULL ),
	glfence( NULL ),
	pPTS( 0 ),
	pOrientation( 0 ),
	buffer( NULL ),
	originQueue( origin )
{
}



Frame::~Frame()
{
	if ( buffer )
		BufferPool::globalInstance()->releaseBuffer( buffer );
	if ( fb )
		fb->setFree( true );
	if ( pb )
		pb->setFree( true );
	if ( glfence )
		glfence->setFree();
	if ( sample )
		delete sample;
}



void Frame::release()
{
	if ( fb ) {
		fb->setFree( true );
		fb = NULL;
	}

	if ( pb ) {
		pb->setFree( true );
		pb = NULL;
	}

	if ( glfence ) {
		glfence->setFree();
		glfence = NULL;
	}

	if ( sample ) {
		delete sample;
		sample = NULL;
	}


	if ( buffer ) {
		BufferPool::globalInstance()->releaseBuffer( buffer );
		buffer = NULL;
	}

	mmi = 0;
	flowA = flowB = 0;
	blendPts = blendWeight = 0;
	audioReversed = false;
	isDuplicate = false;

	if ( originQueue )
		originQueue->enqueue( this );
}



void Frame::setSharedBuffer( Buffer *b )
{
	if ( buffer )
		BufferPool::globalInstance()->releaseBuffer( buffer );
	buffer = b;
	BufferPool::globalInstance()->useBuffer( buffer );
}



void Frame::setVideoFrame( DataType t, int w, int h, double sar, bool il, bool tff, double p, double d, int rot, int size, int bits )
{
	pType = t;
	bitDepth = bits;
	profile.setVideoWidth( w );
	profile.setVideoHeight( h );
	profile.setVideoSAR( sar );
	profile.setVideoInterlaced( il );
	profile.setVideoTopFieldFirst( tff );
	profile.setVideoFrameDuration( d );
	pPTS = p;
	pOrientation = rot;

	if (!size)
		size = videoSize( (DataType)pType, w, h, bitDepth );

	if ( size > 0 && !buffer )
		buffer = BufferPool::globalInstance()->getBuffer( size );
}



// A picture is mixed for each picture of a slow clip: the loops are made to be vectorized.
#if defined(__GNUC__) && !defined(__clang__)
#define VECTORIZED __attribute__((optimize("O3")))
#else
#define VECTORIZED
#endif

static VECTORIZED void mix8( uint8_t *d, const uint8_t *a, const uint8_t *b, int n, int k )
{
	for ( int i = 0; i < n; ++i )
		d[i] = (a[i] * (256 - k) + b[i] * k + 128) >> 8;
}



static VECTORIZED void mix16( uint16_t *d, const uint16_t *a, const uint16_t *b, int n, int k )
{
	for ( int i = 0; i < n; ++i )
		d[i] = (a[i] * (256 - k) + b[i] * k + 128) >> 8;
}



int Frame::videoSize( DataType t, int w, int h, int bits )
{
	int size = w * h;
	int bytes = bits > 8 ? 2 : 1;
	switch ( t ) {
		case YUV420P : return size * 3 / 2 * bytes;
		case YUV422P : return size * 2 * bytes;
		case YUV444P : return size * 3 * bytes;
		case RGBA : return size * 4;
		case RGB : return size * 3;
		default : return 0;
	}
}



bool Frame::mixVideo( Frame *dst, Frame *a, Frame *b, double w )
{
	if ( !a->getBuffer() || !b->getBuffer() || a->type() != b->type() || a->bitDepth != b->bitDepth )
		return false;
	int width = a->profile.getVideoWidth(), height = a->profile.getVideoHeight();
	if ( width != b->profile.getVideoWidth() || height != b->profile.getVideoHeight() )
		return false;
	int size = videoSize( (DataType)a->type(), width, height, a->bitDepth );
	if ( size <= 0 )
		return false;
	dst->setVideoFrame( (DataType)a->type(), width, height, a->profile.getVideoSAR(), a->profile.getVideoInterlaced(),
		a->profile.getVideoTopFieldFirst(), a->pts(), a->profile.getVideoFrameDuration(), a->orientation(), size, a->bitDepth );
	dst->profile = a->profile;
	if ( !dst->getBuffer() )
		return false;

	// 8 bits of weight: the planes of a picture mix as they are, whatever their layout
	int k = qBound( 0, (int)(w * 256 + 0.5), 256 );
	if ( a->bitDepth > 8 )
		mix16( (uint16_t*)dst->data(), (const uint16_t*)a->data(), (const uint16_t*)b->data(), size / 2, k );
	else
		mix8( dst->data(), a->data(), b->data(), size, k );
	dst->blendPts = b->pts();
	dst->blendWeight = w;
	return true;
}



bool Frame::pairVideo( Frame *dst, Frame *a, Frame *b, double w )
{
	if ( !a->getBuffer() || !b->getBuffer() || a->type() != b->type() || a->bitDepth != b->bitDepth || !a->mmi || !b->mmi )
		return false;
	int width = a->profile.getVideoWidth(), height = a->profile.getVideoHeight();
	if ( width != b->profile.getVideoWidth() || height != b->profile.getVideoHeight() )
		return false;
	int size = videoSize( (DataType)a->type(), width, height, a->bitDepth );
	if ( size <= 0 )
		return false;
	dst->setVideoFrame( (DataType)a->type(), width, height, a->profile.getVideoSAR(), a->profile.getVideoInterlaced(),
		a->profile.getVideoTopFieldFirst(), a->pts(), a->profile.getVideoFrameDuration(), a->orientation(), size * 2, a->bitDepth );
	dst->profile = a->profile;
	if ( !dst->getBuffer() )
		return false;
	memcpy( dst->data(), a->data(), size );
	memcpy( dst->data() + size, b->data(), size );
	dst->flowWeight = w;
	dst->flowA = a->mmi;
	dst->flowB = b->mmi;
	dst->blendPts = b->pts();
	dst->blendWeight = w;
	return true;
}



void Frame::setVideoFrame( Frame *src )
{
	profile = src->profile;
	pPTS = src->pts();
	pOrientation = src->orientation();
	bitDepth = src->bitDepth;
}



void Frame::setFBO( FBO *f )
{
	pType = GLTEXTURE;
	if ( fb )
		fb->setFree( true );
	fb = f;
}



void Frame::setPBO( PBO *p )
{
	if ( pb )
		pb->setFree( true );
	pb = p;
}



void Frame::setFence( FENCE *f )
{
	if ( glfence )
		glfence->setFree();
	glfence = f;
}



void Frame::setAudioFrame( int c, int r, int bpc, int samples, double p )
{
	profile.setAudioChannels( c );
	profile.setAudioSampleRate( r );
	pAudioSamples = samples;
	pPTS = p;

	int s = c * bpc * samples;
	if ( s > 0 ) {
		if ( buffer )
			BufferPool::globalInstance()->releaseBuffer( buffer );
		buffer = BufferPool::globalInstance()->getBuffer( s );
	}
}
