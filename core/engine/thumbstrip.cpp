extern "C" {
	#include <libavcodec/avcodec.h>
	#include <libavformat/avformat.h>
	#include <libswscale/swscale.h>
}

#include <algorithm>
#include <math.h>

#include <QBuffer>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QRunnable>
#include <QSaveFile>
#include <QTransform>

#include "engine/util.h"
#include "thumbstrip.h"

#define STRIP_MAGIC 0x4d545354
#define STRIP_VERSION 1
#define MAXIMAGES 3600



int ThumbStrip::indexAt( double time ) const
{
	if ( times.empty() )
		return -1;
	int i = std::lower_bound( times.begin(), times.end(), time ) - times.begin();
	if ( i >= (int)times.size() )
		return times.size() - 1;
	if ( i > 0 && time - times[i - 1] < times[i] - time )
		return i - 1;
	return i;
}



QImage ThumbStrip::image( int index ) const
{
	if ( index < 0 || index >= (int)jpegs.size() )
		return QImage();
	QImage *img = images.object( index );
	if ( img )
		return *img;
	img = new QImage( QImage::fromData( jpegs[index], "JPG" ) );
	QImage copy = *img;
	images.insert( index, img );
	return copy;
}



bool ThumbStrip::save( const QString &cacheFile, const QString &path ) const
{
	QSaveFile file( cacheFile );
	if ( !file.open( QIODevice::WriteOnly ) )
		return false;
	QDataStream out( &file );
	out.setVersion( QDataStream::Qt_5_0 );
	out << (quint32)STRIP_MAGIC << (quint32)STRIP_VERSION << path << fileSize << fileTime << (quint32)times.size();
	for ( size_t i = 0; i < times.size(); ++i )
		out << times[i] << jpegs[i];
	return file.commit();
}



bool ThumbStrip::load( const QString &cacheFile, const QString &path )
{
	QFile file( cacheFile );
	if ( !file.open( QIODevice::ReadOnly ) )
		return false;
	QDataStream in( &file );
	in.setVersion( QDataStream::Qt_5_0 );
	quint32 magic, version, count;
	QString source;
	qint64 size, time;
	in >> magic >> version >> source >> size >> time >> count;
	QFileInfo info( path );
	if ( magic != STRIP_MAGIC || version != STRIP_VERSION || source != path
		|| size != info.size() || time != info.lastModified().toMSecsSinceEpoch()
		|| count > MAXIMAGES * 2 )
		return false;
	for ( quint32 i = 0; i < count && in.status() == QDataStream::Ok; ++i ) {
		double t;
		QByteArray jpeg;
		in >> t >> jpeg;
		times.push_back( t );
		jpegs.push_back( jpeg );
	}
	if ( in.status() != QDataStream::Ok )
		return false;
	fileSize = size;
	fileTime = time;
	complete = true;
	return true;
}



ThumbStripCache::ThumbStripCache()
{
	// decoding is already multithreaded
	pool.setMaxThreadCount( 1 );
	directory = QDir::home().filePath( QString( MACHINTRUC_DIR ) + "/strip" );
}



ThumbStripCache* ThumbStripCache::instance()
{
	// never destroyed: a running job must not delay or crash the exit
	static ThumbStripCache *cache = new ThumbStripCache();
	return cache;
}



QString ThumbStripCache::cacheFile( const QString &path ) const
{
	QByteArray hash = QCryptographicHash::hash( path.toUtf8(), QCryptographicHash::Md5 );
	return directory + "/" + QString( hash.toHex() ) + ".strip";
}



class ThumbStripTask : public QRunnable
{
public:
	ThumbStripTask( const QString &p ) : path( p ) {}
	void run() { ThumbStripCache::instance()->run( path ); }

private:
	QString path;
};



bool ThumbStripCache::isPending( const QString &path )
{
	QMutexLocker ml( &mutex );
	return pending.contains( path );
}



QSharedPointer<const ThumbStrip> ThumbStripCache::get( const QString &path )
{
	QMutexLocker ml( &mutex );
	QSharedPointer<ThumbStrip> strip = results.value( path );
	if ( pending.contains( path ) )
		return strip;

	QFileInfo info( path );
	if ( strip && strip->fileSize == info.size() && strip->fileTime == info.lastModified().toMSecsSinceEpoch() )
		return strip;

	strip = QSharedPointer<ThumbStrip>( new ThumbStrip() );
	if ( strip->load( cacheFile( path ), path ) ) {
		results.insert( path, strip );
		return strip;
	}

	results.remove( path );
	pending.insert( path );
	pool.start( new ThumbStripTask( path ) );
	return QSharedPointer<const ThumbStrip>();
}



// the images already made become visible while the file is being read
void ThumbStripCache::publish( const QString &path, const ThumbStrip &strip )
{
	QSharedPointer<ThumbStrip> copy( new ThumbStrip() );
	copy->complete = strip.complete;
	copy->fileSize = strip.fileSize;
	copy->fileTime = strip.fileTime;
	copy->times = strip.times;
	copy->jpegs = strip.jpegs;

	QMutexLocker ml( &mutex );
	results.insert( path, copy );
}



// scales a decoded frame and appends it, as displayed
static void addImage( ThumbStrip &strip, AVFrame *frame, SwsContext *&sws, AVStream *stream, int rotation, double time )
{
	if ( !strip.times.empty() && time <= strip.times.back() )
		return;

	double sar = av_q2d( frame->sample_aspect_ratio );
	if ( sar <= 0 )
		sar = av_q2d( stream->sample_aspect_ratio );
	if ( sar <= 0 )
		sar = 1.0;
	double aspect = sar * frame->width / frame->height;
	bool turned = rotation == 90 || rotation == 270;
	// size before rotation, the displayed height is HEIGHT
	int h = ThumbStripCache::HEIGHT;
	int w = qBound( 2, (int)(h * aspect + 0.5), 400 );
	if ( turned ) {
		w = ThumbStripCache::HEIGHT;
		h = qBound( 2, (int)(w / aspect + 0.5), 400 );
	}

	// the full range "J" formats are deprecated, the range is given apart
	AVPixelFormat format = (AVPixelFormat)frame->format;
	bool fullRange = frame->color_range == AVCOL_RANGE_JPEG;
	switch ( format ) {
		case AV_PIX_FMT_YUVJ420P: format = AV_PIX_FMT_YUV420P; fullRange = true; break;
		case AV_PIX_FMT_YUVJ422P: format = AV_PIX_FMT_YUV422P; fullRange = true; break;
		case AV_PIX_FMT_YUVJ444P: format = AV_PIX_FMT_YUV444P; fullRange = true; break;
		default: break;
	}
	sws = sws_getCachedContext( sws, frame->width, frame->height, format,
		w, h, AV_PIX_FMT_BGRA, SWS_AREA, NULL, NULL, NULL );
	if ( !sws )
		return;
	bool bt709 = frame->colorspace == AVCOL_SPC_BT709 || (frame->colorspace == AVCOL_SPC_UNSPECIFIED && frame->height >= 720);
	int *inv, *table, srcRange, dstRange, brightness, contrast, saturation;
	if ( sws_getColorspaceDetails( sws, &inv, &srcRange, &table, &dstRange, &brightness, &contrast, &saturation ) >= 0 )
		sws_setColorspaceDetails( sws, sws_getCoefficients( bt709 ? SWS_CS_ITU709 : SWS_CS_ITU601 ),
			fullRange ? 1 : srcRange, table, dstRange, brightness, contrast, saturation );

	QImage img( w, h, QImage::Format_RGB32 );
	uint8_t *data[4] = { img.bits(), NULL, NULL, NULL };
	int lines[4] = { (int)img.bytesPerLine(), 0, 0, 0 };
	sws_scale( sws, frame->data, frame->linesize, 0, frame->height, data, lines );
	if ( rotation )
		img = img.transformed( QTransform().rotate( rotation ) );

	QByteArray jpeg;
	QBuffer buffer( &jpeg );
	buffer.open( QIODevice::WriteOnly );
	if ( !img.save( &buffer, "JPG", 80 ) )
		return;
	strip.times.push_back( time );
	strip.jpegs.push_back( jpeg );
}



void ThumbStripCache::run( const QString &path )
{
	ThumbStrip strip;
	QFileInfo info( path );
	strip.fileSize = info.size();
	strip.fileTime = info.lastModified().toMSecsSinceEpoch();

	AVFormatContext *format = NULL;
	AVCodecContext *codec = NULL;
	SwsContext *sws = NULL;
	AVPacket *packet = av_packet_alloc();
	AVFrame *frame = av_frame_alloc();
	const AVCodec *decoder = NULL;
	int index = -1;

	if ( avformat_open_input( &format, QFile::encodeName( path ).constData(), NULL, NULL ) >= 0
		&& avformat_find_stream_info( format, NULL ) >= 0 )
		index = av_find_best_stream( format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0 );

	// cover art is not a video
	if ( index >= 0 && !(format->streams[index]->disposition & AV_DISPOSITION_ATTACHED_PIC) && decoder ) {
		codec = avcodec_alloc_context3( decoder );
		if ( avcodec_parameters_to_context( codec, format->streams[index]->codecpar ) < 0 )
			avcodec_free_context( &codec );
		else {
			codec->thread_count = 0;
			// frame threading would delay the output
			codec->thread_type = FF_THREAD_SLICE;
			if ( avcodec_open2( codec, decoder, NULL ) < 0 )
				avcodec_free_context( &codec );
		}
	}

	if ( codec ) {
		AVStream *stream = format->streams[index];
		double base = av_q2d( stream->time_base ) * 1000000.0;
		// as the engine does
		int rotation = 0;
		AVDictionaryEntry *tag = av_dict_get( stream->metadata, "rotate", NULL, AV_DICT_IGNORE_SUFFIX );
		if ( tag )
			rotation = ((QString( tag->value ).toInt() % 360) + 360) % 360;

		double interval = 1000000.0;
		if ( format->duration > 0 )
			interval = qMax( interval, (double)format->duration / MAXIMAGES );
		double next = -1e18;

		QElapsedTimer sincePublish;
		sincePublish.start();
		bool flushing = false, finished = false;

		while ( !finished && (int)strip.times.size() < MAXIMAGES ) {
			if ( !flushing ) {
				if ( av_read_frame( format, packet ) < 0 ) {
					flushing = true;
					avcodec_send_packet( codec, NULL );
				}
				else {
					// Only key frames can be decoded alone. In intra only formats
					// they all are, hence the interval.
					if ( packet->stream_index == index && (packet->flags & AV_PKT_FLAG_KEY) ) {
						int64_t ts = packet->pts != AV_NOPTS_VALUE ? packet->pts : packet->dts;
						double time = ts * base;
						if ( ts != AV_NOPTS_VALUE && time >= next - 1000.0 ) {
							next = time + interval;
							avcodec_send_packet( codec, packet );
						}
					}
					av_packet_unref( packet );
				}
			}

			int ret;
			while ( (ret = avcodec_receive_frame( codec, frame )) >= 0 ) {
				if ( frame->best_effort_timestamp != AV_NOPTS_VALUE )
					addImage( strip, frame, sws, stream, rotation, frame->best_effort_timestamp * base );
				av_frame_unref( frame );
			}
			if ( flushing )
				finished = true;

			if ( sincePublish.elapsed() > 1500 ) {
				publish( path, strip );
				sincePublish.restart();
			}
		}
	}

	sws_freeContext( sws );
	av_frame_free( &frame );
	av_packet_free( &packet );
	avcodec_free_context( &codec );
	avformat_close_input( &format );

	strip.complete = true;
	if ( !strip.times.empty() ) {
		QDir().mkpath( directory );
		if ( !strip.save( cacheFile( path ), path ) )
			qDebug() << "Can't write the thumbnail strip of" << path;
	}
	publish( path, strip );

	QMutexLocker ml( &mutex );
	pending.remove( path );
}
