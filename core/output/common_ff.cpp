#include <QDebug>
#include <QMutex>

#include "common_ff.h"
#include "engine/profile.h"



static FFmpegCommon globalFFmpeg;



FFmpegCommon::FFmpegCommon()
	: initDone( false ),
	probed( false )
{
}



bool FFmpegCommon::initFFmpeg()
{
	QMutexLocker ml( &lock );
	if ( !initDone ) {
		
		/*const AVCodecDescriptor *desc = NULL;
		desc = avcodec_descriptor_next( desc );
		while ( desc ) {
			qDebug() << desc->name;
			//qDebug() << "	" << desc->long_name;
			desc = avcodec_descriptor_next( desc );
		}*/
		
		/*const AVOutputFormat *format = NULL;
		format = av_oformat_next( format );
		while ( format ) {
			qDebug() << format->name << avcodec_get_name( format->video_codec ) << avcodec_get_name( format->audio_codec );
			format = av_oformat_next( format );
		}*/
		
		h264CodecNames << "default";
		hevcCodecNames << "default";
		
		void *codecIter = NULL;
		const AVCodec *codec = NULL;
		while ( (codec = av_codec_iterate( &codecIter )) ) {
			if ( codec->type == AVMEDIA_TYPE_VIDEO && av_codec_is_encoder( codec ) ) {
				QString cn = codec->name;
				if (cn.contains("264")) {
					qDebug() << codec->name;
					h264CodecNames << codec->name;
				}
				else if (cn.contains("hevc") || cn.contains("265")) {
					qDebug() << codec->name;
					hevcCodecNames << codec->name;
				}
			}
		}
		// told when the lists are full, not before: another thread would take them for done
		initDone = true;
	}

	return initDone;
}



void FFmpegCommon::prepareEncoder( AVCodecContext *ctx, const QString &encoder, int attempt )
{
	if ( encoder.endsWith( "_qsv" ) && attempt == 0 )
		av_opt_set( ctx->priv_data, "low_power", "1", 0 );
}



// whether it opens with the pictures given to it by the export, in one of the ways it is tried
static bool encoderOpens( const QString &name )
{
	const AVCodec *codec = avcodec_find_encoder_by_name( name.toUtf8().constData() );
	if ( !codec )
		return false;
	for ( int attempt = 0; attempt < FFmpegCommon::encoderAttempts( name ); ++attempt ) {
		AVCodecContext *ctx = avcodec_alloc_context3( codec );
		if ( !ctx )
			return false;
		ctx->width = 1280;
		ctx->height = 720;
		ctx->time_base = (AVRational){ 1, 25 };
		ctx->pix_fmt = FFmpegCommon::encoderPixelFormat( name );
		ctx->bit_rate = 5000000;
		FFmpegCommon::prepareEncoder( ctx, name, attempt );
		bool ok = avcodec_open2( ctx, codec, NULL ) >= 0;
		avcodec_free_context( &ctx );
		if ( ok )
			return true;
	}
	return false;
}



void FFmpegCommon::probeEncoders()
{
	QMutexLocker ml( &lock );
	if ( probed )
		return;
	initFFmpeg();

	// the failures are expected
	int level = av_log_get_level();
	av_log_set_level( AV_LOG_QUIET );
	QStringList *lists[] = { &h264CodecNames, &hevcCodecNames };
	for ( QStringList *list : lists ) {
		for ( int i = list->count() - 1; i >= 0; --i ) {
			if ( list->at( i ) != "default" && !encoderOpens( list->at( i ) ) )
				list->removeAt( i );
		}
	}
	av_log_set_level( level );
	probed = true;
}



AVSampleFormat FFmpegCommon::convertProfileSampleFormat( int f )
{
	if ( f == Profile::SAMPLE_FMT_32F )
		return AV_SAMPLE_FMT_FLT;

	return AV_SAMPLE_FMT_S16;
}



qint64 FFmpegCommon::convertProfileAudioLayout( int layout )
{
	if ( layout == Profile::LAYOUT_51 )
		return AV_CH_LAYOUT_5POINT1 ;

	return AV_CH_LAYOUT_STEREO;
}



FFmpegCommon* FFmpegCommon::getGlobalInstance()
{
	return &globalFFmpeg;
}
