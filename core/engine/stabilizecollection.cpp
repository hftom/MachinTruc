extern "C" { 
	#include "vidstab/vidstab.h"
}

#include <QDebug>
#include <QCryptographicHash>
#include <QDataStream>

#include "util.h"
#include "input/input_ff.h"
#include "stabilizecollection.h"

#define STABILIZE_DIR "stab"
// the motion of the camera, as found by the analysis; this extension is no longer the
// one of the transforms already smoothed, which are not used any more
#define STABILIZE_EXTENSION ".stab"
#define STABILIZE_MAGIC 0x4d545331   // MTS1

#ifdef Q_OS_UNIX
#include <sys/resource.h>
#endif



StabilizeCollection StabilizeCollection::globalInstance = StabilizeCollection();



StabilizeCollection* StabilizeCollection::getGlobalInstance()
{
	return &globalInstance;
}



StabilizeCollection::StabilizeCollection() : QObject()
{
	QDir dir;
	cdStabilizeDir( dir );
	
	connect( &checkDetectionTimer, SIGNAL(timeout()), this, SLOT(checkDetectionThreads()) );
}



bool StabilizeCollection::cdStabilizeDir( QDir &dir )
{
	dir = QDir::home();
	if ( !dir.cd( MACHINTRUC_DIR ) ) {
		if ( !dir.mkdir( MACHINTRUC_DIR ) ) {
			qDebug() << "Can't create" << MACHINTRUC_DIR << "directory.";
			return false;
		}
		if ( !dir.cd( MACHINTRUC_DIR ) )
			return false;
	}
	if ( !dir.cd( STABILIZE_DIR ) ) {
		if ( !dir.mkdir( STABILIZE_DIR ) ) {
			qDebug() << "Can't create" << STABILIZE_DIR << "directory.";
			return false;
		}
		if ( !dir.cd( STABILIZE_DIR ) )
			return false;
	}

	return true;
}



QString StabilizeCollection::pathToFileName( QString path )
{
	return QCryptographicHash::hash( path.toUtf8(), QCryptographicHash::Sha256 ).toHex();
}



void StabilizeCollection::checkDetectionThreads()
{
	QMutexLocker ml( &lock );
	int working = 0;

	for ( int i = 0; i < stabDetect.count(); ++i ) {
		StabMotionDetect *stab = stabDetect.at( i );
		if (stab->isOutDatedQuery()) {
			stab->stop();
			stabDetect.takeAt( i-- );
			delete stab;
		}
		else if ( stab->getStarted() ) {
			if ( !stab->isRunning() ) {
				if ( stab->getFinishedSuccess() ) {
					StabilizeRaw *raw = stab->getRawOwnership();
					stabItems.append( new StabilizeItem( stab->getFileName(), raw ) );
				}
				else {
					stabItems.append( new StabilizeItem( stab->getFileName(), NULL ) );
				}
				stabDetect.takeAt( i-- );
				delete stab;
			}
			else {
				++working;
			}
		}
	}
	
	for ( int i = 0; i < stabDetect.count(); ++i ) {
		if ( working > 1 )
			break;
		StabMotionDetect *stab = stabDetect.at( i );
		if ( !stab->getStarted() ) {
			stab->go();
			++working;
		}
	}
	
	if ( !stabDetect.count() )
		checkDetectionTimer.stop();
}



bool StabilizeCollection::hasTransforms( QString fileName )
{
	QDir dir;
	if ( !cdStabilizeDir( dir ) )
		return false;
	
	QFile f( dir.filePath( pathToFileName( fileName ) + STABILIZE_EXTENSION ) );
	return f.exists();
}



StabilizeRaw* StabilizeCollection::getRaw( Source *source, int &status, int &progress )
{
	QMutexLocker ml( &lock );
	foreach( StabilizeItem *it, stabItems ) {
		if ( it->getSourceName() == source->getFileName() ) {
			if ( it->getRaw() ) {
				it->use();
				status = StabilizeTransform::STABREADY;
				return it->getRaw();
			}
			else {
				status = StabilizeTransform::STABERROR;
				return NULL;
			}
		}
	}
	
	QDir dir;
	if ( !cdStabilizeDir( dir ) ) {
		status = StabilizeTransform::STABERROR;
		return NULL;
	}
	
	QString path = dir.filePath( pathToFileName( source->getFileName() ) + STABILIZE_EXTENSION );
	if ( QFile::exists( path ) ) {
		StabilizeRaw *raw = new StabilizeRaw();
		if ( !loadRaw( path, *raw ) || raw->count() < 2 ) {
			delete raw;
			status = StabilizeTransform::STABERROR;
			return NULL;
		}
		StabilizeItem *stab = new StabilizeItem( source->getFileName(), raw );
		stabItems.append( stab );
		stab->use();
		status = StabilizeTransform::STABREADY;
		return stab->getRaw();
	}
	
	for ( int i = 0; i < stabDetect.count(); ++i ) {
		StabMotionDetect *detect = stabDetect.at( i );
		if ( detect->getFileName() == source->getFileName() ) {
			if ( detect->getStarted() ) {
				status = StabilizeTransform::STABINPROGRESS;
				progress = detect->getProgress();
			}
			else {
				status = StabilizeTransform::STABENQUEUED;
			}
			detect->setLastQuery();
			return NULL;
		}
	}
	
	stabDetect.append( new StabMotionDetect( source ) );
	// the timer is of the thread of the interface: it is not started from another one
	if ( !checkDetectionTimer.isActive() )
		QMetaObject::invokeMethod( &checkDetectionTimer, "start", Qt::QueuedConnection, Q_ARG( int, 3000 ) );
	
	status = StabilizeTransform::STABENQUEUED;
	return NULL;
}



void StabilizeCollection::releaseRaw( StabilizeRaw *raw )
{
	QMutexLocker ml( &lock );
	for( int i = 0; i < stabItems.count(); ++i ) {
		StabilizeItem *it = stabItems.at( i );
		if ( it->getRaw() == raw ) {
			if ( it->release() )
				delete stabItems.takeAt( i );
			break;
		}
	}
}



StabMotionDetect::StabMotionDetect( Source *aSource )
	: progress( 0 ),
	started( false ),
	finishedSuccess( false ),
	source( aSource ),
	fileName( aSource->getFileName() ),
	raw( NULL )
{
	source->use();
	lastQuery = QDateTime::currentDateTime();
}



StabMotionDetect::~StabMotionDetect()
{
	stop();
	source->release();
}



StabilizeRaw* StabMotionDetect::getRawOwnership()
{
	StabilizeRaw *ret = raw;
	raw = NULL;
	return ret;
}



void StabMotionDetect::go()
{
	if ( isRunning() )
		return;
	raw = new StabilizeRaw();
	running = true;
	start( QThread::LowestPriority );
	started = true;
}



void StabMotionDetect::stop()
{
	running = false;
	wait();
	delete raw;
	raw = NULL;
}
	

	
void StabMotionDetect::run()
{
#ifdef Q_OS_UNIX
	setpriority( PRIO_PROCESS, 0, 19 );
#else
	setPriority(LowestPriority);
#endif
	
	Profile sourceProfile = source->getProfile();
	Profile outProfile = sourceProfile;
	if ( sourceProfile.getVideoInterlaced() ) {
		outProfile.setVideoFrameRate( outProfile.getVideoFrameRate() * 2.0 );
		outProfile.setVideoFrameDuration( outProfile.getVideoFrameDuration() / 2.0 );
	}

	InputFF *input = new InputFF();
	if ( !input->open( source->getFileName() ) ) {
		delete input;
		return;
	}
	input->setProfile( sourceProfile, outProfile );
	input->openSeekPlay( source->getFileName(), sourceProfile.getStreamStartTime() );
	Frame *f = input->getVideoFrame();
	if ( !f ) {
		input->play( false );
		delete input;
		return;
	}
	
	VSMotionDetect md;
	VSMotionDetectConfig conf = vsMotionDetectGetDefaultConfig( "detect" );
	conf.shakiness = 10;
	conf.accuracy = 15;
	VSPixelFormat format = PF_YUV420P;
	if ( f->type() == Frame::YUV422P )
		format = PF_YUV422P;
	VSFrameInfo fi;
	vsFrameInfoInit( &fi, sourceProfile.getVideoWidth(), sourceProfile.getVideoHeight(), format );
	vsMotionDetectInit( &md, &conf, &fi );
	
	VSTransformData data;
	VSTransformConfig config;
	config = vsTransformGetDefaultConfig( "stabilize" );
	VSFrameInfo fi_src, fi_dst;
	vsFrameInfoInit( &fi_src, sourceProfile.getVideoWidth(), sourceProfile.getVideoHeight(), format );
	vsFrameInfoInit( &fi_dst, sourceProfile.getVideoWidth(), sourceProfile.getVideoHeight(), format );
	vsTransformDataInit( &data, &config, &fi_src, &fi_dst );
	
	int nSamples = sourceProfile.getAudioSampleRate() * outProfile.getVideoFrameDuration() / MICROSECOND;
	double startPts = sourceProfile.getStreamStartTime();
	double endPts = sourceProfile.getStreamStartTime() + sourceProfile.getStreamDuration();
	
	QList<double> ptsList;
	QList<VSTransform> transList;

	do {
		progress = qMax( 0.0, qMin( (f->pts() - startPts) * 100 / (endPts - startPts), 99.0 ) );
		LocalMotions localmotions;
		VSFrame vsFrame;
		vsFrameFillFromBuffer( &vsFrame, f->data(), &md.fi );
		if ( vsMotionDetection( &md, &localmotions, &vsFrame ) == VS_OK ) {
			transList.append( vsMotionsToTransform( &data, &localmotions, 0 ) );
			if ( f->pts() >= endPts || (ptsList.count() > 0 && f->pts() <= ptsList.last() ) )
				finishedSuccess = true;
			ptsList.append( f->pts() );
		}
		else{
			running = false;
		}
		vs_vector_del( &localmotions );

		delete f;
		// consume audio
		if ( (f = input->getAudioFrame( nSamples )) )
			delete f;
		f = NULL;
		
		if ( !finishedSuccess )
			f = input->getVideoFrame();
		
	} while ( running && f );
	
	if ( f )
		delete f;
	input->play( false );
	delete input;
	
	if ( finishedSuccess ) {
		if ( transList.count() < 2 ) {
			finishedSuccess = false;
		}
		else {
			raw->width = sourceProfile.getVideoWidth();
			raw->height = sourceProfile.getVideoHeight();
			for ( int i = 0; i < transList.count(); ++i ) {
				raw->pts.append( ptsList[i] );
				raw->x.append( transList[i].x );
				raw->y.append( transList[i].y );
				raw->alpha.append( transList[i].alpha );
			}

			QDir dir;
			if ( StabilizeCollection::cdStabilizeDir( dir ) )
				StabilizeCollection::saveRaw( dir.filePath( StabilizeCollection::pathToFileName( source->getFileName() ) + STABILIZE_EXTENSION ), *raw );
		}
	}
	
	vsTransformDataCleanup( &data );
	vsMotionDetectionCleanup( &md );
}



QList<StabilizeTransform> StabilizeCollection::smooth( const StabilizeRaw &raw, double halfWindow )
{
	QList<StabilizeTransform> list;
	int n = raw.count();
	if ( n < 2 )
		return list;

	// the rate the motion was measured at
	double fps = MICROSECOND * (n - 1) / qMax( raw.pts.last() - raw.pts.first(), 1.0 );
	VSTransformConfig config = vsTransformGetDefaultConfig( "stabilize" );
	config.smoothing = qMax( 1, (int)( halfWindow * fps + 1e-3 ) );
	config.optZoom = 2;
	config.zoomSpeed = 6.0 / fps;

	VSFrameInfo fi;
	vsFrameInfoInit( &fi, raw.width, raw.height, PF_YUV420P );
	VSTransformData data;
	vsTransformDataInit( &data, &config, &fi, &fi );
	VSTransformations trans;
	vsTransformationsInit( &trans );
	trans.ts = (VSTransform*)vs_zalloc( sizeof(VSTransform) * n );
	trans.len = n;
	for ( int i = 0; i < n; ++i ) {
		trans.ts[i].x = raw.x[i];
		trans.ts[i].y = raw.y[i];
		trans.ts[i].alpha = raw.alpha[i];
	}
	vsPreprocessTransforms( &data, &trans );
	for ( int i = 0; i < trans.len; ++i )
		list.append( StabilizeTransform( raw.pts[i], trans.ts[i].x, trans.ts[i].y, trans.ts[i].alpha, trans.ts[i].zoom ) );

	vsTransformDataCleanup( &data );
	vsTransformationsCleanup( &trans );
	return list;
}



bool StabilizeCollection::saveRaw( const QString &path, const StabilizeRaw &raw )
{
	QFile f( path );
	if ( !f.open( QIODevice::WriteOnly | QIODevice::Truncate ) )
		return false;
	QDataStream data( &f );
	data.setVersion( QDataStream::Qt_5_0 );
	data << (quint32)STABILIZE_MAGIC << (qint32)raw.width << (qint32)raw.height << (qint32)raw.count();
	for ( int i = 0; i < raw.count(); ++i )
		data << raw.pts[i] << raw.x[i] << raw.y[i] << raw.alpha[i];
	f.close();
	return data.status() == QDataStream::Ok;
}



bool StabilizeCollection::loadRaw( const QString &path, StabilizeRaw &raw )
{
	QFile f( path );
	if ( !f.open( QIODevice::ReadOnly ) )
		return false;
	QDataStream data( &f );
	data.setVersion( QDataStream::Qt_5_0 );
	quint32 magic;
	qint32 w, h, n;
	data >> magic >> w >> h >> n;
	// a file cut short or of something else is not trusted
	if ( data.status() != QDataStream::Ok || magic != STABILIZE_MAGIC || w < 1 || h < 1 || n < 0 || n > 50000000 )
		return false;
	raw = StabilizeRaw();
	raw.width = w;
	raw.height = h;
	for ( int i = 0; i < n; ++i ) {
		double pts;
		float x, y, alpha;
		data >> pts >> x >> y >> alpha;
		if ( data.status() != QDataStream::Ok ) {
			raw = StabilizeRaw();
			return false;
		}
		raw.pts.append( pts );
		raw.x.append( x );
		raw.y.append( y );
		raw.alpha.append( alpha );
	}
	return true;
}
