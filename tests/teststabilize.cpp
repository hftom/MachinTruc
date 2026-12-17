extern "C" {
	#include "vidstab/vidstab.h"
}

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTest>
#include <QTemporaryDir>

#include "engine/stabilizecollection.h"
#include "engine/filtercollection.h"
#include "engine/source.h"
#include "vfx/glstabilize.h"
#include "engine/util.h"
#include "input/input_ff.h"

#include "teststabilize.h"



namespace {

const int W = 1280, H = 720;

// A camera swaying slowly and shaking fast, 20 s: the motion between each frame and the previous one
StabilizeRaw sway( double fps, double slowAmplitude, double fastAmplitude )
{
	StabilizeRaw raw;
	raw.width = W;
	raw.height = H;
	int n = qRound( 20 * fps );
	double last = 0;
	for ( int i = 0; i < n; ++i ) {
		double t = i / fps;
		// the position of the content, so that the motion measured is its opposite
		double position = slowAmplitude * sin( 2 * M_PI * 0.3 * t ) + fastAmplitude * sin( 2 * M_PI * 4.1 * t + 1 );
		raw.pts.append( t * MICROSECOND );
		raw.x.append( i ? -( position - last ) : 0 );
		raw.y.append( 0 );
		raw.alpha.append( 0 );
		last = position;
	}
	return raw;
}

// the path the viewer sees: the content moved by the correction
QVector<double> seen( const StabilizeRaw &raw, const QList<StabilizeTransform> &list )
{
	QVector<double> path;
	double content = 0;
	for ( int i = 0; i < raw.count(); ++i ) {
		content += -raw.x[i];
		path << content + list.at( i ).x;
	}
	return path;
}

double rms( const QVector<double> &v, int skip )
{
	double mean = 0, s = 0;
	int n = 0;
	for ( int i = skip; i < v.count() - skip; ++i ) {
		mean += v[i];
		++n;
	}
	mean /= n;
	for ( int i = skip; i < v.count() - skip; ++i )
		s += ( v[i] - mean ) * ( v[i] - mean );
	return sqrt( s / n );
}

double acceleration( const QVector<double> &v, int skip )
{
	double s = 0;
	int n = 0;
	for ( int i = skip + 1; i < v.count() - skip - 1; ++i ) {
		double a = v[i + 1] - 2 * v[i] + v[i - 1];
		s += a * a;
		++n;
	}
	return sqrt( s / n );
}

}



void TestStabilize::smoothingKeepsWhatIsSlow()
{
	StabilizeRaw raw = sway( 25, 20, 3 );
	QList<StabilizeTransform> quick = StabilizeCollection::smooth( raw, 0.2 );
	QList<StabilizeTransform> slow = StabilizeCollection::smooth( raw, 2.0 );
	QCOMPARE( quick.count(), raw.count() );
	QCOMPARE( slow.count(), raw.count() );
	// the times are those of the frames
	QCOMPARE( quick.at( 17 ).pts, raw.pts.at( 17 ) );

	QVector<double> none, a = seen( raw, quick ), b = seen( raw, slow );
	for ( int i = 0; i < raw.count(); ++i )
		none << ( i ? none.last() : 0 ) - raw.x[i];
	const int skip = 60;
	// the fast shake is taken away in both, and more of the sway by the longer one
	QVERIFY( acceleration( a, skip ) < acceleration( none, skip ) / 5 );
	QVERIFY( acceleration( b, skip ) < acceleration( a, skip ) );
	QVERIFY2( rms( b, skip ) < rms( a, skip ) * 0.6, qPrintable( QString( "%1 against %2" ).arg( rms( b, skip ) ).arg( rms( a, skip ) ) ) );
	// a camera which does not move is not moved
	StabilizeRaw still = sway( 25, 0, 0 );
	QList<StabilizeTransform> kept = StabilizeCollection::smooth( still, 0.5 );
	for ( int i = 0; i < kept.count(); ++i )
		QVERIFY( qAbs( kept.at( i ).x ) < 1e-4 && qAbs( kept.at( i ).y ) < 1e-4 && qAbs( kept.at( i ).alpha ) < 1e-6 );
}



void TestStabilize::zoomHidesTheBorders()
{
	StabilizeRaw raw = sway( 25, 20, 3 );
	QList<StabilizeTransform> list = StabilizeCollection::smooth( raw, 0.5 );
	// at least what the largest shift needs, which is a percent of the width
	double largest = 0, zoom = 0;
	for ( int i = 0; i < list.count(); ++i ) {
		largest = qMax( largest, (double)qAbs( list.at( i ).x ) );
		zoom = qMax( zoom, (double)list.at( i ).zoom );
	}
	QVERIFY2( zoom >= 0.95 * 100 * 2 * largest / W, qPrintable( QString( "zoom %1, shift %2" ).arg( zoom ).arg( largest ) ) );
	QVERIFY( zoom < 60 );
}



// 25 images a second: half a second is 12 frames, as it was
void TestStabilize::defaultSmoothingIsTheFormerOne()
{
	StabilizeRaw raw = sway( 25, 20, 3 );
	QList<StabilizeTransform> list = StabilizeCollection::smooth( raw, 0.5 );

	VSTransformConfig config = vsTransformGetDefaultConfig( "stabilize" );
	config.smoothing = 25 / 2;
	config.optZoom = 2;
	config.zoomSpeed = 6.0 / 25;
	VSFrameInfo fi;
	vsFrameInfoInit( &fi, W, H, PF_YUV420P );
	VSTransformData data;
	vsTransformDataInit( &data, &config, &fi, &fi );
	VSTransformations trans;
	vsTransformationsInit( &trans );
	trans.ts = (VSTransform*)vs_zalloc( sizeof(VSTransform) * raw.count() );
	trans.len = raw.count();
	for ( int i = 0; i < raw.count(); ++i ) {
		trans.ts[i].x = raw.x[i];
		trans.ts[i].y = raw.y[i];
		trans.ts[i].alpha = raw.alpha[i];
	}
	vsPreprocessTransforms( &data, &trans );
	for ( int i = 0; i < raw.count(); ++i ) {
		QCOMPARE( list.at( i ).x, (float)trans.ts[i].x );
		QCOMPARE( list.at( i ).zoom, (float)trans.ts[i].zoom );
	}
	vsTransformDataCleanup( &data );
	vsTransformationsCleanup( &trans );
}



void TestStabilize::rawMotionIsSavedAndRead()
{
	QTemporaryDir dir;
	QVERIFY( dir.isValid() );
	StabilizeRaw raw = sway( 50, 5, 1 );
	raw.alpha[10] = 0.0123f;
	raw.y[11] = -2.5f;
	QString path = dir.filePath( "motion.stab" );
	QVERIFY( StabilizeCollection::saveRaw( path, raw ) );

	StabilizeRaw back;
	QVERIFY( StabilizeCollection::loadRaw( path, back ) );
	QCOMPARE( back.width, W );
	QCOMPARE( back.height, H );
	QCOMPARE( back.pts, raw.pts );
	QCOMPARE( back.x, raw.x );
	QCOMPARE( back.y, raw.y );
	QCOMPARE( back.alpha, raw.alpha );
	// and smoothed the same
	QCOMPARE( StabilizeCollection::smooth( back, 0.5 ).count(), StabilizeCollection::smooth( raw, 0.5 ).count() );
	QCOMPARE( StabilizeCollection::smooth( back, 0.5 ).at( 100 ).x, StabilizeCollection::smooth( raw, 0.5 ).at( 100 ).x );
}



void TestStabilize::damagedFilesAreNotTrusted()
{
	QTemporaryDir dir;
	QVERIFY( dir.isValid() );
	StabilizeRaw raw = sway( 25, 5, 1 ), back;
	QString path = dir.filePath( "motion.stab" );
	QVERIFY( StabilizeCollection::saveRaw( path, raw ) );
	QByteArray bytes;
	{
		QFile f( path );
		QVERIFY( f.open( QIODevice::ReadOnly ) );
		bytes = f.readAll();
	}
	auto write = [&]( const QString &name, const QByteArray &data ) {
		QFile f( dir.filePath( name ) );
		f.open( QIODevice::WriteOnly );
		f.write( data );
		return dir.filePath( name );
	};
	QVERIFY( !StabilizeCollection::loadRaw( dir.filePath( "absent.stab" ), back ) );
	// cut short
	QVERIFY( !StabilizeCollection::loadRaw( write( "short.stab", bytes.left( bytes.size() / 2 ) ), back ) );
	QCOMPARE( back.count(), 0 );
	// the former kind of file, or any other
	QVERIFY( !StabilizeCollection::loadRaw( write( "other.stab", QByteArray( 4000, 'x' ) ), back ) );
	QVERIFY( !StabilizeCollection::loadRaw( write( "empty.stab", QByteArray() ), back ) );
}



// The whole analysis, on a short video made by ffmpeg when there is one: a moving test pattern.
void TestStabilize::analysisOfAVideo()
{
	QString video = QDir::currentPath() + "/stabilized.mp4";
	QFile::remove( video );
	QProcess ffmpeg;
	ffmpeg.start( "ffmpeg", QStringList() << "-y" << "-loglevel" << "error" << "-f" << "lavfi" << "-i" << "testsrc2=size=640x360:rate=25"
		<< "-t" << "2" << "-pix_fmt" << "yuv420p" << video );
	if ( !ffmpeg.waitForFinished( 30000 ) || ffmpeg.exitCode() != 0 || !QFile::exists( video ) )
		QSKIP( "no ffmpeg to make a video" );

	InputFF probe;
	Profile profile;
	QVERIFY( probe.probe( video, &profile ) );
	Source *source = new Source( InputBase::FFMPEG, video, profile );
	StabilizeCollection *collection = StabilizeCollection::getGlobalInstance();

	// the analysis runs in the background, and is looked at now and then
	int status = StabilizeTransform::STABERROR, progress = 0;
	StabilizeRaw *raw = collection->getRaw( source, status, progress );
	for ( int i = 0; i < 600 && !raw && status != StabilizeTransform::STABERROR; ++i ) {
		QTest::qWait( 50 );
		raw = collection->getRaw( source, status, progress );
	}
	QVERIFY2( raw, qPrintable( QString( "status %1" ).arg( status ) ) );
	QCOMPARE( status, (int)StabilizeTransform::STABREADY );
	QCOMPARE( raw->width, 640 );
	QCOMPARE( raw->height, 360 );
	// the frames of two seconds, one of them lost at most
	QVERIFY2( raw->count() >= 49 && raw->count() <= 51, qPrintable( QString::number( raw->count() ) ) );
	QCOMPARE( StabilizeCollection::smooth( *raw, 0.5 ).count(), raw->count() );
	int frames = raw->count();

	// the next time it is read from the file
	collection->releaseRaw( raw );
	raw = collection->getRaw( source, status, progress );
	QVERIFY( raw );
	QCOMPARE( status, (int)StabilizeTransform::STABREADY );
	QCOMPARE( raw->count(), frames );
	collection->releaseRaw( raw );
	QVERIFY( collection->hasTransforms( video ) );
}



// The filter smooths what the analysis found when it is shown, and again when the setting changes.
void TestStabilize::settingIsAppliedWhileShowing()
{
	StabilizeRaw raw = sway( 25, 20, 3 );
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLStabilize" );
	GLStabilize *stab = static_cast<GLStabilize*>( f.data() );
	Parameter *smoothing = NULL;
	foreach ( Parameter *p, f->getParameters() ) {
		if ( p->id == "smoothing" )
			smoothing = p;
	}
	QVERIFY( smoothing );
	// as it was: half a second
	QCOMPARE( smoothing->value.toDouble(), 0.5 );

	QList<Effect*> effects = stab->getMovitEffects();
	Frame frame;
	frame.setPts( raw.pts.at( 200 ) );
	Profile profile;
	stab->raw = &raw;
	QVERIFY( stab->process( effects, 0, &frame, &profile ) );
	QCOMPARE( stab->smoothedWith, 0.5 );
	QCOMPARE( stab->transforms.count(), raw.count() );
	float first = stab->transforms.at( 200 ).x;
	QCOMPARE( first, StabilizeCollection::smooth( raw, 0.5 ).at( 200 ).x );

	smoothing->value = 2.0;
	QVERIFY( stab->process( effects, 0, &frame, &profile ) );
	QCOMPARE( stab->smoothedWith, 2.0 );
	QVERIFY( stab->transforms.at( 200 ).x != first );
	QCOMPARE( stab->transforms.at( 200 ).x, StabilizeCollection::smooth( raw, 2.0 ).at( 200 ).x );

	// not smoothed again for nothing
	stab->transforms[200].x = 123;
	QVERIFY( stab->process( effects, 0, &frame, &profile ) );
	QCOMPARE( stab->transforms.at( 200 ).x, 123.0f );

	stab->raw = NULL;
	qDeleteAll( effects );
}



// An analysis which waits or runs is asked for again by name when another project is opened, while the first one
// has let go its clips: its source must still be there.
void TestStabilize::waitingAnalysisKeepsItsSource()
{
	Source *source = new Source( "/nowhere/waiting-analysis.mp4" );
	QCOMPARE( source->refcount, 1 );
	StabMotionDetect *detect = new StabMotionDetect( source );
	QCOMPARE( source->refcount, 2 );
	// the project lets go its use of it
	source->release();
	QCOMPARE( source->refcount, 1 );
	QCOMPARE( detect->getFileName(), QString( "/nowhere/waiting-analysis.mp4" ) );
	// one more, to look at it after the analysis is gone
	source->use();
	delete detect;
	QCOMPARE( source->refcount, 1 );
	source->release();
}
