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



// the pictures of a clip which speeds up or slows down are those which the file has where the clip is
void TestInputFF::pictureFollowsAChangingSpeed_data()
{
	QTest::addColumn<double>( "from" );
	QTest::addColumn<double>( "to" );
	QTest::addColumn<bool>( "reversed" );
	QTest::newRow( "speeds up" ) << 0.5 << 1.8 << false;
	QTest::newRow( "slows down" ) << 1.6 << 0.3 << false;
	QTest::newRow( "reversed, speeds up" ) << 0.5 << 1.5 << true;
	QTest::newRow( "reversed, slows down" ) << 1.4 << 0.4 << true;
}



void TestInputFF::pictureFollowsAChangingSpeed()
{
	QFETCH( double, from );
	QFETCH( double, to );
	QFETCH( bool, reversed );
	const double frame = 40000;

	InputFF *in = new InputFF();
	Profile prof;
	in->probe( VIDEOTEST, &prof );
	// the clip uses the 14 pictures of the file
	SourceTiming timing;
	timing.map.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, from ) << TimeMap::Key( 12 * frame, to ) );
	timing.start = 0;
	timing.length = VIDEOTESTNFRAMES * frame;
	timing.frame = frame;
	timing.reversed = reversed;
	// the length of the clip: the end of the file is where it ends
	double clipLength = timing.map.timeOfSpan( timing.length );
	int count = clipLength / frame;
	QVERIFY( count > 8 );

	Profile outProf = prof;
	double mean = timing.length / clipLength;
	outProf.setVideoFrameRate( 25.0 / mean );
	outProf.setVideoFrameDuration( MICROSECOND / outProf.getVideoFrameRate() );
	in->setProfile( prof, outProf );
	in->setSourceTiming( timing );
	in->openSeekPlay( VIDEOTEST, reversed ? timing.length - frame : 0, reversed );

	// where the picture of the slot k should be
	auto expected = [&]( int k ) {
		double end = timing.map.span( 0, (k + 1) * frame );
		// the file has no more pictures than it has
		return qBound( 0.0, reversed ? (timing.length - end) / frame : end / frame - 1, VIDEOTESTNFRAMES - 1.0 );
	};
	int last = -1;
	for ( int k = 0; k < count; ++k ) {
		Frame *f = in->getVideoFrame();
		QVERIFY2( f, qPrintable( QString::number( k ) ) );
		int color = f->data()[0] + 2 * f->data()[prof.getVideoWidth() * prof.getVideoHeight() * 5 / 4];
		delete f;
		int index = -1;
		for ( int i = 0; i < VIDEOTESTNFRAMES; ++i ) {
			if ( frameColors[i] == color )
				index = i;
		}
		QVERIFY2( index >= 0, qPrintable( QString( "slot %1" ).arg( k ) ) );
		// a picture is taken for the slot when its end is within the width of the slot of that of the slot
		double width = timing.map.span( k * frame, (k + 1) * frame ) / frame;
		// (a reversed clip starts from the picture before the last, which is one more picture of difference)
		QVERIFY2( qAbs( index - expected( k ) ) <= (reversed ? 1.0 : 0.75) + width, qPrintable( QString( "slot %1: picture %2, expected %3" ).arg( k ).arg( index ).arg( expected( k ) ) ) );
		// never back, whatever the speed
		if ( last >= 0 )
			QVERIFY2( reversed ? index <= last : index >= last, qPrintable( QString( "slot %1: %2 after %3" ).arg( k ).arg( index ).arg( last ) ) );
		last = index;
	}
	// the clip ends with the file
	QVERIFY2( reversed ? last <= 2 : last >= VIDEOTESTNFRAMES - 3, qPrintable( QString::number( last ) ) );
	in->play( false );
	delete in;
}



// A clip which starts between two pictures of its file, and begins slowly: its pictures follow the moments of the clip, from the place
// which was asked, not from the picture which was found there. A gap of 15 ms of file is 0.3 s of the clip at a speed of 0.05, and
// every picture after it would be that much too early.
void TestInputFF::pictureStartsWhereTheClipIsAskedTo()
{
	const double frame = 40000;
	// not on a picture of the file: the nearest one is before it
	const double start = 3 * frame + 15000;

	InputFF *in = new InputFF();
	Profile prof;
	in->probe( VIDEOTEST, &prof );
	SourceTiming timing;
	timing.map.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, 0.05 ) << TimeMap::Key( 1.5 * MICROSECOND, 0.5 ) );
	timing.start = start;
	timing.length = 8 * frame;
	timing.frame = frame;
	double clipLength = timing.map.timeOfSpan( timing.length );
	int count = clipLength / frame;
	QVERIFY( count > 20 );

	Profile outProf = prof;
	outProf.setVideoFrameRate( 25.0 * timing.map.constantSpeed() );
	outProf.setVideoFrameDuration( MICROSECOND / outProf.getVideoFrameRate() );
	in->setProfile( prof, outProf );
	in->setSourceTiming( timing );
	in->openSeekPlay( VIDEOTEST, start, false );

	int worst = 0;
	for ( int k = 0; k < count; ++k ) {
		Frame *f = in->getVideoFrame();
		QVERIFY2( f, qPrintable( QString::number( k ) ) );
		int color = f->data()[0] + 2 * f->data()[prof.getVideoWidth() * prof.getVideoHeight() * 5 / 4];
		delete f;
		int index = -1;
		for ( int i = 0; i < VIDEOTESTNFRAMES; ++i ) {
			if ( frameColors[i] == color )
				index = i;
		}
		QVERIFY2( index >= 0, qPrintable( QString( "slot %1" ).arg( k ) ) );
		// the picture of the file at or before the beginning or the end of the slot
		int low = (int)floor( ( start + timing.map.span( 0, k * frame ) ) / frame );
		int high = (int)floor( ( start + timing.map.span( 0, (k + 1) * frame ) ) / frame );
		worst = qMax( worst, qMax( low - index, index - high ) );
		QVERIFY2( index >= low && index <= high, qPrintable( QString( "slot %1: picture %2, the file is at %3 to %4 there" ).arg( k ).arg( index ).arg( low ).arg( high ) ) );
	}
	in->play( false );
	delete in;
}



// the colour of a picture, as the first values of its planes
static void firstValues( Frame *f, int width, int height, int &y, int &v )
{
	y = f->data()[0];
	v = f->data()[width * height * 5 / 4];
}



void TestInputFF::mixOfTwoPictures()
{
	for ( int bits : { 8, 10 } ) {
		Frame a, b, mix;
		int w = 4, h = 2;
		a.setVideoFrame( Frame::YUV420P, w, h, 1.0, false, false, 1000, 40000, 0, 0, bits );
		b.setVideoFrame( Frame::YUV420P, w, h, 1.0, false, false, 41000, 40000, 0, 0, bits );
		int size = Frame::videoSize( Frame::YUV420P, w, h, bits );
		QCOMPARE( size, w * h * 3 / 2 * (bits > 8 ? 2 : 1) );
		if ( bits > 8 ) {
			uint16_t *pa = (uint16_t*)a.data(), *pb = (uint16_t*)b.data();
			for ( int i = 0; i < size / 2; ++i ) {
				pa[i] = 100 + i;
				pb[i] = 900 + 3 * i;
			}
		}
		else {
			for ( int i = 0; i < size; ++i ) {
				a.data()[i] = 10 + i;
				b.data()[i] = 250 - i;
			}
		}
		QVERIFY( Frame::mixVideo( &mix, &a, &b, 0.25 ) );
		QCOMPARE( mix.type(), (int)Frame::YUV420P );
		QCOMPARE( mix.profile.getVideoWidth(), w );
		QCOMPARE( mix.pts(), 1000.0 );
		for ( int i = 0; i < (bits > 8 ? size / 2 : size); ++i ) {
			double x = bits > 8 ? ((uint16_t*)a.data())[i] : a.data()[i];
			double y = bits > 8 ? ((uint16_t*)b.data())[i] : b.data()[i];
			double got = bits > 8 ? ((uint16_t*)mix.data())[i] : mix.data()[i];
			QVERIFY2( qAbs( got - (x + 0.25 * (y - x)) ) <= 1.0, qPrintable( QString( "%1 bits, value %2" ).arg( bits ).arg( i ) ) );
		}
		// the ends are the pictures
		Frame first, last;
		QVERIFY( Frame::mixVideo( &first, &a, &b, 0 ) );
		QVERIFY( Frame::mixVideo( &last, &a, &b, 1 ) );
		QCOMPARE( memcmp( first.data(), a.data(), size ), 0 );
		QCOMPARE( memcmp( last.data(), b.data(), size ), 0 );
		// not the same kind of picture: nothing is made
		Frame other, none;
		other.setVideoFrame( Frame::YUV444P, w, h, 1.0, false, false, 0, 40000, 0, 0, bits );
		QVERIFY( !Frame::mixVideo( &none, &a, &other, 0.5 ) );
		QVERIFY( !none.getBuffer() );
	}
}



// the pictures of a clip which goes slower than its file are mixed with the next one, when asked
void TestInputFF::slowPicturesCanBeMixed_data()
{
	QTest::addColumn<double>( "speed" );
	QTest::addColumn<bool>( "blend" );
	QTest::addColumn<bool>( "reversed" );
	QTest::newRow( "slow, mixed" ) << 0.25 << true << false;
	QTest::newRow( "slow, not mixed" ) << 0.25 << false << false;
	QTest::newRow( "very slow, mixed" ) << 0.1 << true << false;
	QTest::newRow( "fast, mixed: nothing to mix" ) << 2.0 << true << false;
	QTest::newRow( "reversed, slow, mixed" ) << 0.25 << true << true;
	QTest::newRow( "reversed, slow, not mixed" ) << 0.25 << false << true;
	QTest::newRow( "reversed, fast, mixed: nothing to mix" ) << 2.0 << true << true;
}



void TestInputFF::slowPicturesCanBeMixed()
{
	QFETCH( double, speed );
	QFETCH( bool, blend );
	QFETCH( bool, reversed );
	const double frame = 40000;
	const int n = VIDEOTESTNFRAMES;

	// what the pictures of the file are
	int ys[n], vs[n];
	{
		InputFF *in = new InputFF();
		Profile prof;
		in->probe( VIDEOTEST, &prof );
		in->setProfile( prof, prof );
		in->openSeekPlay( VIDEOTEST, prof.getStreamStartTime() );
		for ( int i = 0; i < n; ++i ) {
			Frame *f = in->getVideoFrame();
			QVERIFY( f );
			firstValues( f, prof.getVideoWidth(), prof.getVideoHeight(), ys[i], vs[i] );
			delete f;
		}
		in->play( false );
		delete in;
	}
	// the picture must not be the same two times in a row for the test to mean something
	for ( int i = 1; i < n; ++i )
		QVERIFY( ys[i] != ys[i - 1] || vs[i] != vs[i - 1] );

	InputFF *in = new InputFF();
	Profile prof;
	in->probe( VIDEOTEST, &prof );
	SourceTiming timing;
	timing.map.setConstant( speed );
	timing.start = 0;
	timing.length = n * frame;
	timing.frame = frame;
	timing.blend = blend;
	Profile outProf = prof;
	// as the sampler does: a picture of the project lasts that much of the file
	outProf.setVideoFrameRate( 25.0 / speed );
	outProf.setVideoFrameDuration( MICROSECOND / outProf.getVideoFrameRate() );
	in->setProfile( prof, outProf );
	timing.reversed = reversed;
	in->setSourceTiming( timing );
	// a reversed clip starts at the last picture
	double first = reversed ? (n - 1) * frame : 0;
	in->openSeekPlay( VIDEOTEST, first, reversed );

	int count = n * frame / (frame * speed) - 1;
	int mixed = 0;
	for ( int k = 0; k < count; ++k ) {
		Frame *f = in->getVideoFrame();
		QVERIFY2( f, qPrintable( QString::number( k ) ) );
		int y, v;
		firstValues( f, prof.getVideoWidth(), prof.getVideoHeight(), y, v );
		delete f;
		// the moment of the middle of the picture, in pictures of the file
		double moment = reversed ? (n - 1) - (k + 0.5) * speed : (k + 0.5) * speed;
		// before the first picture of the file there is nothing to mix it with
		if ( moment < 0 )
			break;
		int i = qMin( (int)moment, n - 1 );
		double w = moment - i;
		bool slow = speed < 1;
		if ( !blend || !slow || i == n - 1 )
			w = 0;
		// not mixed and reversed: the nearest, which the picture before the moment is not always
		if ( !blend && reversed )
			i = qBound( 0, qRound( moment ), n - 1 );
		double ey = ys[i] + w * ((i + 1 < n ? ys[i + 1] : ys[i]) - ys[i]);
		double ev = vs[i] + w * ((i + 1 < n ? vs[i + 1] : vs[i]) - vs[i]);
		if ( blend && slow ) {
			QVERIFY2( qAbs( y - ey ) <= 2 && qAbs( v - ev ) <= 2, qPrintable( QString( "picture %1: %2 %3, expected %4 %5" ).arg( k ).arg( y ).arg( v ).arg( ey ).arg( ev ) ) );
			if ( y != ys[i] || v != vs[i] )
				++mixed;
		}
		else {
			// a picture of the file, whole
			bool found = false;
			for ( int j = 0; j < n; ++j )
				found = found || (ys[j] == y && vs[j] == v);
			QVERIFY2( found, qPrintable( QString( "picture %1: %2 %3 is not one of the file" ).arg( k ).arg( y ).arg( v ) ) );
		}
	}
	if ( blend && speed < 1 )
		QVERIFY2( mixed > count / 2, qPrintable( QString::number( mixed ) ) );
	in->play( false );
	delete in;
}



// a file whose pictures get lighter by 2 at each one: where a mixed picture is tells in its lightness, across the blocks the file is read by
void TestInputFF::mixedPicturesFollowTheMoment_data()
{
	QTest::addColumn<double>( "speed" );
	QTest::addColumn<bool>( "reversed" );
	QTest::newRow( "forward" ) << 0.2 << false;
	QTest::newRow( "forward, not aligned" ) << 0.37 << false;
	QTest::newRow( "backward" ) << 0.2 << true;
	QTest::newRow( "backward, not aligned" ) << 0.37 << true;
}



void TestInputFF::mixedPicturesFollowTheMoment()
{
	QFETCH( double, speed );
	QFETCH( bool, reversed );
	const double frame = 40000;
	const int n = 100;

	InputFF *in = new InputFF();
	Profile prof;
	QVERIFY( in->probe( "ramp.mp4", &prof ) );
	SourceTiming timing;
	timing.map.setConstant( speed );
	timing.start = 0;
	timing.length = n * frame;
	timing.frame = frame;
	timing.blend = true;
	timing.reversed = reversed;
	Profile outProf = prof;
	outProf.setVideoFrameRate( 25.0 / speed );
	outProf.setVideoFrameDuration( MICROSECOND / outProf.getVideoFrameRate() );
	in->setProfile( prof, outProf );
	in->setSourceTiming( timing );
	in->openSeekPlay( "ramp.mp4", reversed ? (n - 1) * frame : 0, reversed );

	int count = (n - 2) / speed;
	double previous = -1;
	int worst = 0;
	QSet<int> values;
	for ( int k = 0; k < count; ++k ) {
		Frame *f = in->getVideoFrame();
		QVERIFY2( f, qPrintable( QString::number( k ) ) );
		int y = f->data()[0];
		delete f;
		double moment = reversed ? (n - 1) - (k + 0.5) * speed : (k + 0.5) * speed;
		double expected = 16 + 2 * qBound( 0.0, moment, n - 1.0 );
		worst = qMax( worst, (int)qAbs( y - expected ) );
		values << y;
		QVERIFY2( qAbs( y - expected ) <= 3, qPrintable( QString( "picture %1: %2, expected %3" ).arg( k ).arg( y ).arg( expected ) ) );
		// never a step: the next picture is a little further
		if ( previous >= 0 )
			QVERIFY2( reversed ? y <= previous + 1 : y >= previous - 1, qPrintable( QString( "picture %1: %2 after %3" ).arg( k ).arg( y ).arg( previous ) ) );
		previous = y;
	}
	// the 100 pictures of the file are 100 lightnesses, two apart; mixed, nearly all of the ones between come too
	QVERIFY2( values.count() > 150, qPrintable( QString::number( values.count() ) ) );
	in->play( false );
	delete in;
}



void TestInputFF::readSomeTakesWhatIsThere()
{
	AudioFrameList list;
	int bps = list.getBytesPerSample();
	for ( int i = 0; i < 3; ++i ) {
		AudioFrame *af = new AudioFrame( bps, 48000 );
		uint8_t *d = af->write( 0, 100 );
		memset( d, i + 1, 100 * bps );
		af->writeDone( i * 1000, 100 );
		list.append( af );
	}
	QVector<uint8_t> out( 400 * bps, 0 );
	// part of a frame, then the rest of it and the beginning of the next one
	QCOMPARE( list.readSome( out.data(), 30 ), 30 );
	QCOMPARE( (int)out[29 * bps], 1 );
	QCOMPARE( list.readSome( out.data(), 100 ), 100 );
	QCOMPARE( (int)out[69 * bps], 1 );
	QCOMPARE( (int)out[70 * bps], 2 );
	QCOMPARE( (int)out[99 * bps], 2 );
	// no more than there is
	QCOMPARE( list.readSome( out.data(), 400 ), 170 );
	QCOMPARE( (int)out[0], 2 );
	QCOMPARE( (int)out[69 * bps], 2 );
	QCOMPARE( (int)out[70 * bps], 3 );
	QCOMPARE( list.readSome( out.data(), 400 ), 0 );
	QCOMPARE( list.count(), 0 );
}



// a sound which rises with time, so that what is read tells where in the file it was
void TestInputFF::soundFollowsAChangingSpeed_data()
{
	QTest::addColumn<double>( "from" );
	QTest::addColumn<double>( "to" );
	QTest::addColumn<bool>( "reversed" );
	QTest::newRow( "speeds up" ) << 0.5 << 2.0 << false;
	QTest::newRow( "slows down" ) << 2.0 << 0.5 << false;
	QTest::newRow( "reversed" ) << 0.7 << 1.8 << true;
}



void TestInputFF::soundFollowsAChangingSpeed()
{
	QFETCH( double, from );
	QFETCH( double, to );
	QFETCH( bool, reversed );
	const int RATE = 48000;
	const int SECONDS = 12;
	// the value of the sample n is n / 20, the file lasts 12 s: 0 to 28800
	QString path = QDir::currentPath() + "/rising.wav";
	{
		QFile file( path );
		QVERIFY( file.open( QIODevice::WriteOnly ) );
		QByteArray data;
		for ( int n = 0; n < RATE * SECONDS; ++n ) {
			qint16 v = n / 20;
			data.append( (const char*)&v, 2 );
		}
		QDataStream header( &file );
		header.setByteOrder( QDataStream::LittleEndian );
		file.write( "RIFF" );
		header << (quint32)(36 + data.size());
		file.write( "WAVEfmt " );
		header << (quint32)16 << (quint16)1 << (quint16)1 << (quint32)RATE << (quint32)(RATE * 2) << (quint16)2 << (quint16)16;
		file.write( "data" );
		header << (quint32)data.size();
		file.write( data );
	}

	InputFF *in = new InputFF();
	Profile prof;
	QVERIFY( in->probe( path, &prof ) );
	Profile outProf = prof;
	outProf.setAudioFormat( Profile::SAMPLE_FMT_32F );
	outProf.setAudioSampleRate( RATE );
	// stereo, as the project: the mono file is made two (each at 0.707 of it)
	outProf.setAudioChannels( 2 );
	outProf.setAudioLayout( Profile::LAYOUT_STEREO );
	in->setProfile( prof, outProf );

	SourceTiming timing;
	timing.map.setKeys( QList<TimeMap::Key>() << TimeMap::Key( 0, from ) << TimeMap::Key( 5 * MICROSECOND, to ) );
	timing.start = 0;
	timing.length = SECONDS * MICROSECOND;
	timing.frame = 40000;
	timing.reversed = reversed;
	in->setSourceTiming( timing );
	// a reversed clip, played forward, reads the file from its end: from the last picture, as the sampler does
	double from0 = reversed ? timing.length - timing.frame : 0;
	in->openSeekPlay( path, from0, reversed );

	double t0 = timing.map.timeOfSpan( reversed ? timing.start + timing.length - from0 : from0 );
	int j = 0;
	for ( int k = 0; k < 40; ++k ) {
		Frame *f = in->getAudioFrame( 1920 );
		QVERIFY( f );
		const float *d = (const float*)f->data();
		for ( int i = 0; i < 1920; ++i, ++j ) {
			double t = t0 + j * (double)MICROSECOND / RATE;
			double moved = timing.map.span( t0, t ) * RATE / MICROSECOND;
			double expectedSample = reversed ? from0 * RATE / MICROSECOND - moved : from0 * RATE / MICROSECOND + moved;
			double got = d[i * 2] * 32768.0 * 20.0 / 0.70710678;
			// the value of the file is a step of 20 samples
			QVERIFY2( qAbs( got - expectedSample ) < 50, qPrintable( QString( "sample %1: at %2 for %3" ).arg( j ).arg( got ).arg( expectedSample ) ) );
		}
		delete f;
	}
	in->play( false );
	delete in;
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
