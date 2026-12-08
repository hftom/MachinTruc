#include "input/input_ff.h"
#include "input/input_image.h"
#include "engine/bufferpool.h"

#include "testinputff.h"



// test.mp4 : 720x576@25p, 14 frames.
#define VIDEOTEST "test.mp4"
#define VIDEOTESTNFRAMES 14

// Y[0] + 2 * U[0]
static int frameColors[] = { 491, 261, 521, 253, 242, 510, 502, 267, 397, 263, 257, 391, 387, 382 };




void TestInputFF::probeReturnsTrue()
{
	InputFF *in = new InputFF();
	Profile prof;
	bool b = in->probe( VIDEOTEST, &prof );
	delete in;
    QVERIFY( b == true );
}



void TestInputFF::probeReturnsFalse()
{
	InputFF *in = new InputFF();
	Profile prof;
	bool b = in->probe( "testinputff.h", &prof );
	delete in;
    QVERIFY( b == false );
}



void TestInputFF::streamDurationCorrectlyDetected()
{
	InputFF *in = new InputFF();
	Profile prof;
	bool b = in->probe( VIDEOTEST, &prof );
	delete in;
    QVERIFY( b == true && prof.getStreamDuration() == prof.getVideoFrameDuration() * VIDEOTESTNFRAMES );
}


bool checkEqual( int *first, int *second, int size )
{
	for ( int i = 0; i < size; ++i ) {
		if ( first[i] != second[i] ) {
			for ( i = 0; i < size; ++i )
				qDebug() << first[i] << second[i];
			return false;
		}
	}
	return true;
}



void TestInputFF::allFramesDecoded()
{
	InputFF *in = new InputFF();
	Profile prof;
	in->probe( VIDEOTEST, &prof );
	in->setProfile( prof, prof );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	int i = 0;
	Frame *f;
	int colors[VIDEOTESTNFRAMES];
	memset( colors, 0, VIDEOTESTNFRAMES * sizeof(int) );
	while ( i < VIDEOTESTNFRAMES && (f = in->getVideoFrame()) ) {
		uint8_t *data = f->data();
		colors[i] = data[0] + 2 * data[prof.getVideoWidth() * prof.getVideoHeight() * 5 / 4];
		delete f;
		++i;
	}
	in->play( false );
	delete in;
    QVERIFY( i == VIDEOTESTNFRAMES 
			&& checkEqual( frameColors, colors, VIDEOTESTNFRAMES ) );
}



void TestInputFF::seekBackOneFrameFromEnd()
{
	InputFF *in = new InputFF();
	Profile prof;
	in->probe( VIDEOTEST, &prof );
	in->setProfile( prof, prof );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	double pts = 0, duration = 0;
	Frame *f;
	int i = 0;
	while ( i < VIDEOTESTNFRAMES && (f = in->getVideoFrame()) ) {
		pts = f->pts();
		duration = f->profile.getVideoFrameDuration();
		delete f;
		++i;
	}
	in->openSeekPlay( VIDEOTEST, pts - duration );
	f = in->getVideoFrame();
	pts = f->pts();
	int color = f->data()[0] + 2 * f->data()[prof.getVideoWidth() * prof.getVideoHeight() * 5 / 4];
	delete f;
	in->play( false );
	delete in;
    QVERIFY( pts == prof.getStreamStartTime() + prof.getStreamDuration() - (prof.getVideoFrameDuration() * 2.0)
			&& color == frameColors[VIDEOTESTNFRAMES - 2] );
}



void TestInputFF::seekStart()
{
	InputFF *in = new InputFF();
	Profile prof;
	in->probe( VIDEOTEST, &prof );
	in->setProfile( prof, prof );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	Frame *f;
	int i = 0;
	while ( i < VIDEOTESTNFRAMES && (f = in->getVideoFrame()) ) {
		delete f;
		++i;
	}
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	f = in->getVideoFrame();
	double pts = f->pts();
	int color = f->data()[0] + 2 * f->data()[prof.getVideoWidth() * prof.getVideoHeight() * 5 / 4];
	delete f;
	in->play( false );
	delete in;
    QVERIFY( pts == prof.getStreamStartTime()
			&& color == frameColors[0] );
}



void TestInputFF::resampleDoubleFrameRate()
{
	InputFF *in = new InputFF();
	Profile prof, outProf;
	in->probe( VIDEOTEST, &prof );
	outProf = prof;
	outProf.setVideoFrameRate( 2.0 * prof.getVideoFrameRate() );
	outProf.setVideoFrameDuration( MICROSECOND / outProf.getVideoFrameRate() );
	in->setProfile( prof, outProf );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	int colors[VIDEOTESTNFRAMES * 2];
	memset( colors, 0, VIDEOTESTNFRAMES * 2 * sizeof(int) );
	Frame *f;
	int i = 0;
	while ( i < VIDEOTESTNFRAMES * 2 && (f = in->getVideoFrame()) ) {
		colors[i] = f->data()[0] + 2 * f->data()[prof.getVideoWidth() * prof.getVideoHeight() * 5 / 4];
		delete f;
		++i;
	}
	in->play( false );
	delete in;
	int framecol[VIDEOTESTNFRAMES * 2];
	int k = 0;
	while ( k < VIDEOTESTNFRAMES * 2 ) {
		framecol[k] = frameColors[k/2];
		framecol[k+1] = frameColors[k/2];
		k += 2;
	}
    QVERIFY( i == 2 * VIDEOTESTNFRAMES
			&& checkEqual( colors, framecol, VIDEOTESTNFRAMES * 2 ) );
}



void TestInputFF::resampleTripleFrameRate()
{
	InputFF *in = new InputFF();
	Profile prof, outProf;
	in->probe( VIDEOTEST, &prof );
	outProf = prof;
	outProf.setVideoFrameRate( 3.0 * prof.getVideoFrameRate() );
	outProf.setVideoFrameDuration( MICROSECOND / outProf.getVideoFrameRate() );
	in->setProfile( prof, outProf );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	int colors[VIDEOTESTNFRAMES * 3];
	memset( colors, 0, VIDEOTESTNFRAMES * 3 * sizeof(int) );
	Frame *f;
	int i = 0;
	while ( i < VIDEOTESTNFRAMES * 3 && (f = in->getVideoFrame()) ) {
		colors[i] = f->data()[0] + 2 * f->data()[prof.getVideoWidth() * prof.getVideoHeight() * 5 / 4];
		delete f;
		++i;
	}
	in->play( false );
	delete in;
	int framecol[VIDEOTESTNFRAMES * 3];
	int k = 0;
	while ( k < VIDEOTESTNFRAMES * 3 ) {
		framecol[k] = framecol[k+1] = framecol[k+2] = frameColors[k/3];
		k += 3;
	}
    QVERIFY( i == 3 * VIDEOTESTNFRAMES
			&& checkEqual( colors, framecol, VIDEOTESTNFRAMES * 3 ) );
}



void TestInputFF::resampleHalfFrameRate()
{
	InputFF *in = new InputFF();
	Profile prof, outProf;
	in->probe( VIDEOTEST, &prof );
	outProf = prof;
	outProf.setVideoFrameRate( prof.getVideoFrameRate() / 2.0 );
	outProf.setVideoFrameDuration( MICROSECOND / outProf.getVideoFrameRate() );
	in->setProfile( prof, outProf );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	int colors[VIDEOTESTNFRAMES / 2];
	memset( colors, 0, VIDEOTESTNFRAMES / 2 * sizeof(int) );
	Frame *f;
	int i = 0;
	while ( i < VIDEOTESTNFRAMES / 2 && (f = in->getVideoFrame()) ) {
		colors[i] = f->data()[0] + 2 * f->data()[prof.getVideoWidth() * prof.getVideoHeight() * 5 / 4];
		delete f;
		++i;
	}
	in->play( false );
	delete in;
	int framecol[VIDEOTESTNFRAMES / 2];
	int k = 0;
	while ( k < VIDEOTESTNFRAMES / 2 ) {
		framecol[k] = frameColors[k * 2];
		k += 1;
	}
    QVERIFY( i == VIDEOTESTNFRAMES / 2
			&& checkEqual( colors, framecol, VIDEOTESTNFRAMES / 2 ) );
}



void TestInputFF::memLeakTest()
{
	/*int numInputs = 10;
	QList<InputFF*> in;
	QList<int> index;

	Profile outProf;
	outProf.setVideoFrameRate( 30000. / 1001. );
	outProf.setVideoFrameDuration( MICROSECOND / outProf.getVideoFrameRate() );
	outProf.setVideoWidth( 1280 );
	outProf.setVideoHeight( 720 );
	outProf.setVideoSAR( 1. );
	outProf.setVideoInterlaced( false );
	outProf.setVideoTopFieldFirst( true );
	outProf.setAudioSampleRate( DEFAULTSAMPLERATE );
	outProf.setAudioChannels( 6 );
	outProf.setAudioLayout( Profile::LAYOUT_51 );
	
	for ( int i = 0; i < numInputs; ++i )
		in.append( new InputFF() );

	QStringList path;
	QList<Profile*> prof;

	path.append( "/partage/SD66/2013-10-05-amboise/00021.mkv" );
	path.append( "/home/cris/praz_de_lys-2010.vob" );
	path.append( "/home/cris/00116.mkv" );
	path.append( "/home/cris/ama.mp4" );
	path.append( "/home/cris/Devel/MachinTruc/build/big_buck_bunny_1080p_h264.mov" );
	path.append( "/home/cris/CLIP0011.AVI");
	path.append( "/home/cris/GRAVITY_TRAILER_5-2K-HDTN.mp4" );
	path.append( "/home/cris/30fps.mpg" );
	path.append( "/partage/SD66/2013-10-05-amboise/00021.mkv" );

	for ( int i = 0; i < path.count(); ++i ) {
		prof.append( new Profile() );
		in.first()->probe( path[i], prof[i] );
	}
	
	for ( int i = 0; i < numInputs; ++i )
		index.append( i % path.count() );
	
	while ( 1 ) {
		for ( int i = 0; i < numInputs; ++i ) {
			in[i]->setProfile( *prof[ index[i] ], outProf );
			in[i]->openSeekPlay( path[ index[i] ], prof[ index[i] ]->getStreamStartTime() );
		}
		Frame *f;
		int j = 0;
		int samples = outProf.getAudioSampleRate() * outProf.getVideoFrameDuration() / MICROSECOND;
		while ( j++ < 20  ) {
			for ( int i = 0; i < numInputs; ++i ) {
				if ( (f = in[i]->getVideoFrame()) )
					delete f;
				if ( (f = in[i]->getAudioFrame( samples )) )
					delete f;
			}
		}
		for ( int i = 0; i < numInputs; ++i ) {
			in[i]->play( false );
			index[i] = index[i] > path.count() - 2 ? 0 : index[i] + 1;
		}
	}

	for ( int i = 0; i < numInputs; ++i )
		delete in[i];
	for ( int i = 0; i < path.count(); ++i )
		delete prof[i];*/
	
	/*QTime time;
	time.start();
	
	QList<InputFF*> in;
	int numInputs = 4;
	for ( int i = 0; i < numInputs; ++i )
		in.append( new InputFF() );

	Profile prof;
	QString video = "/partage/Films/NEIL_YOUNG-HEART_OF_GOLD.vob";//"/home/cris/Canal+4k.Demo.Trailer.2160p.HDTV.H.264.MP3.2.0-jTV.avi";
	in[0]->probe( video, &prof );
	for ( int i = 0; i < numInputs; ++i )
		in[i]->setProfile( prof, prof );
	double pts = prof.getStreamStartTime() + prof.getStreamDuration() - (prof.getVideoFrameDuration() * 2.0);
	int samples = prof.getAudioSampleRate() * prof.getVideoFrameDuration() / MICROSECOND;
	Frame *f;
	int loop = 0;
	for ( int i = 0; i < numInputs; ++i )
		in[i]->openSeekPlay( video, pts, true );

	while ( pts > prof.getStreamStartTime() + (prof.getVideoFrameDuration() * 2.0) ) {
		for ( int i = 0; i < numInputs; ++i ) {
			if ( (f = in[i]->getVideoFrame()) ) {
				pts = f->pts();
				delete f;
			}
			if ( (f = in[i]->getAudioFrame( samples )) ) {
				pts = f->pts();
				delete f;
			}
			//printf("PTS : %f\n", pts);
		}
		++loop;
	}
	qDebug() << "LOOP" << loop << "elapsed:" << time.elapsed();
	
	while ( !in.isEmpty() ) {
		InputFF *input = in.takeLast();
		input->play( false );
		delete input;
	}*/
	
#define DONTCARE true
    QVERIFY( DONTCARE );
}



// what a file which does not open leaves must not be taken for a picture or a sound
void TestInputFF::decoderStartsWithNothing()
{
	alignas( FFDecoder ) unsigned char raw[sizeof( FFDecoder )];
	memset( raw, 0xff, sizeof( raw ) );
	FFDecoder *d = new ( raw ) FFDecoder();
	QVERIFY( !d->haveVideo && !d->haveAudio );
	QCOMPARE( d->doYadif, (int)FFDecoder::NoYadif );
	d->~FFDecoder();
}



// the file has moved, and it is read backward: no waiting for a picture which does not come
void TestInputFF::aFileWhichMovedIsReadBackwardWithoutWaiting()
{
	InputFF *in = new InputFF();
	Profile prof;
	QVERIFY( in->probe( VIDEOTEST, &prof ) );
	in->setProfile( prof, prof );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	Frame *f = in->getVideoFrame();
	QVERIFY( f );
	delete f;
	in->openSeekPlay( "/no/such/file.mp4", prof.getStreamStartTime() + MICROSECOND, true );
	f = in->getVideoFrame();
	QVERIFY( !f );
	QVERIFY( !in->getAudioFrame( 1920 ) );
	in->play( false );
	delete in;
}



// the last read of a stream which ends takes what there is, never more than the buffer holds
void TestInputFF::lastReadOfASoundIsBounded()
{
	AudioFrameList list;
	for ( int i = 0; i < 3; ++i ) {
		AudioFrame *af = new AudioFrame( list.getBytesPerSample(), 48000 );
		uint8_t *d = af->write( 0, 100 );
		memset( d, i + 1, 100 * list.getBytesPerSample() );
		af->writeDone( i * 1000, 100 );
		list.append( af );
	}
	QVector<uint8_t> out( 400 * list.getBytesPerSample(), 0xee );
	// more is there than the buffer holds: the frames which fit are read, the others stay
	int n = list.readUpTo( out.data(), 250 );
	QCOMPARE( n, 200 );
	QCOMPARE( list.count(), 1 );
	QCOMPARE( (int)out[200 * list.getBytesPerSample()], 0xee );
	QCOMPARE( list.readUpTo( out.data(), 250 ), 100 );
	QCOMPARE( list.readUpTo( out.data(), 250 ), 0 );
}



// a profile given to an input which is running is not lost: it is the one it plays with after the next start
void TestInputFF::profileGivenWhileRunningIsUsedAtTheNextStart()
{
	InputFF *in = new InputFF();
	Profile prof;
	QVERIFY( in->probe( VIDEOTEST, &prof ) );
	in->setProfile( prof, prof );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	Frame *f = in->getVideoFrame();
	QVERIFY( f );
	delete f;
	Profile other = prof;
	other.setVideoFrameRate( 50 );
	other.setVideoFrameDuration( MICROSECOND / 50 );
	in->setProfile( prof, other );
	in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
	f = in->getVideoFrame();
	QVERIFY( f );
	delete f;
	QVERIFY( qAbs( in->outProfile.getVideoFrameRate() - 50 ) < 1e-6 );
	in->play( false );
	delete in;
}



// a picture of 24 bits has its lines padded to 4 bytes by Qt: the width of 5 gives 15 bytes a line, which are 16 in the picture
void TestInputFF::imageOfAnyWidthIsNotSkewed()
{
	QImage image( 5, 3, QImage::Format_RGB888 );
	QCOMPARE( image.bytesPerLine(), 16 );
	for ( int y = 0; y < 3; ++y )
		for ( int x = 0; x < 5; ++x )
			image.setPixel( x, y, qRgb( 10 * x + 1, 20 * y + 2, 100 ) );
	InputImage in;
	in.setImage( image );
	QVERIFY( !in.rgba );
	QVERIFY( in.buffer );
	const uint8_t *d = in.buffer->data();
	for ( int y = 0; y < 3; ++y )
		for ( int x = 0; x < 5; ++x ) {
			const uint8_t *p = d + ( y * 5 + x ) * 3;
			QCOMPARE( (int)p[0], 10 * x + 1 );
			QCOMPARE( (int)p[1], 20 * y + 2 );
			QCOMPARE( (int)p[2], 100 );
		}
}



// a buffer bigger than a chunk holds is not left without memory
void TestInputFF::hugeBufferHasItsOwnChunk()
{
	BufferPool *pool = BufferPool::globalInstance();
	// a chunk of the big slices is of 128 MiB: this is more
	const int size = 140 * 1024 * 1024;
	Buffer *b = pool->getBuffer( size );
	QVERIFY( b );
	QVERIFY( b->data() );
	// the end is there to write
	b->data()[size - 1] = 7;
	pool->releaseBuffer( b );
	// a bigger count of slices than a float tells: the exact number
	MemChunk chunk( 1000, 128 );
	Buffer *c = chunk.getBuffer( 16 * 1024 * 1024 + 1 );
	QVERIFY( !c );
	Buffer *d = chunk.getBuffer( 100 * 1000 );
	QVERIFY( d );
	QCOMPARE( d->numSlices, 100 );
	chunk.release( d );
	delete d;
}
