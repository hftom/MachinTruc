#ifndef COMMONFF_H
#define COMMONFF_H

extern "C" {
#include <libavcodec/avcodec.h>

#include <libavformat/avformat.h>

#include <libswresample/swresample.h>
	
#include <libavutil/imgutils.h>
#include <libavutil/dict.h>
#include <libavutil/opt.h>
#include <libavutil/channel_layout.h>
#include <libavutil/common.h>
#include <libavutil/mathematics.h>
#include <libavutil/samplefmt.h>
//#include <libavutil/parseutils.h>

#include <libswscale/swscale.h>
	
#include <libavfilter/avfilter.h>
#include <libavcodec/avcodec.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
}

#include <QMutex>
#include <QStringList>



const int NCFR = 8;
const double CommonFrameRates[NCFR][2] = {
	{ 24000., 1001. },
	{ 24., 1. },
	{ 25., 1. },
	{ 30000., 1001. },
	{ 30., 1. },
	{ 50., 1. },
	{ 60000., 1001. },
	{ 60., 1. },
};



// the colors of what is exported: BT.709, or BT.601 for standard definition
inline bool isHighDefinition( int width, int height )
{
	return width * height > 1280 * 576;
}



class FFmpegCommon
{
public:
	FFmpegCommon();
	bool initFFmpeg();
	static FFmpegCommon* getGlobalInstance();
	
	// only the encoders which do work on this machine
	QStringList getH264Codecs() {
		probeEncoders();
		return h264CodecNames;
	}
	QStringList getHevcCodecs() {
		probeEncoders();
		return hevcCodecNames;
	}
	
	// the pictures an encoder of the export is given: those of Intel take no other than NV12
	static AVPixelFormat encoderPixelFormat( const QString &encoder ) {
		return encoder.endsWith( "_qsv" ) ? AV_PIX_FMT_NV12 : AV_PIX_FMT_YUV420P;
	}
	// The ways an encoder can be opened, tried in this order, the first which works being kept. The Quick Sync of
	// the GPUs before the 11th generation has no other encoder than the low power one for H.264, and no other
	// constant quality than the quantizer: it is asked that way first, then the way of the GPUs which have more.
	static int encoderAttempts( const QString &encoder ) {
		return encoder.endsWith( "_qsv" ) ? 2 : 1;
	}
	static void prepareEncoder( AVCodecContext *ctx, const QString &encoder, int attempt );
	AVSampleFormat convertProfileSampleFormat( int f );
	qint64 convertProfileAudioLayout( int layout );
	
private:
	void probeEncoders();

	// the lists are filled by the first one who asks, whatever the thread, the others wait for them
	QMutex lock{ QMutex::Recursive };
	bool initDone;
	bool probed;
	QStringList hevcCodecNames;
	QStringList h264CodecNames;
};

#endif // COMMONFF_H
