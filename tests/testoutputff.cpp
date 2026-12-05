#include <unistd.h>

#include "input/input_ff.h"
#include "output/output_ff.h"

#include "testoutputff.h"

#include "gui/renderingdialog.h"

#include <QDir>
#include <QFile>
#ifdef Q_OS_UNIX
#include <csignal>
#include <sys/resource.h>
#endif

// test.mp4 : 720x576@25p, 14 frames.
#define VIDEOTEST "test.mp4"
#define VIDEOTESTNFRAMES 14



void TestOutputFF::encode()
{	
	InputFF *in = new InputFF();
	Profile prof;
	QString file = VIDEOTEST;//"/home/cris/Videos/amandine-4M.mkv";
	in->probe( file, &prof );
	in->setProfile( prof, prof );
	in->openSeekPlay( file, prof.getStreamStartTime() );
	
	MQueue<Frame*> audioFrames;
	audioFrames.enqueue( new Frame( &audioFrames ) );
	
	MQueue<Frame*> encodeAudioFrames;
	MQueue<Frame*> encodeVideoFrames;
	
	OutputFF *out = new OutputFF( &encodeVideoFrames, &encodeAudioFrames );
	double end = prof.getStreamStartTime() + prof.getStreamDuration();
	end -= prof.getVideoFrameDuration() * 3.0 / 2.0;
	bool ok = out->init( "encode.mkv", prof, 1, OutputFF::VCODEC_HEVC, "", end );
	
	int bps = prof.getAudioChannels() * prof.bytesPerChannel( &prof );
	int nSamples = prof.getAudioSampleRate() / prof.getVideoFrameRate();
	
	int i = 0;
	Frame *f;
	double pts = 0;
	if ( ok ) {
		out->startEncode( false );
		while ( pts <= end ) {
			if ( audioFrames.queueEmpty() ) {
				usleep( 1000 );
				continue;
			}
			f = in->getVideoFrame();
			pts = f->pts();
			encodeVideoFrames.enqueue( f );
			//make silence
			f = audioFrames.dequeue();
			f->setAudioFrame( prof.getAudioChannels(), prof.getAudioSampleRate(),
							  prof.bytesPerChannel( &prof ), nSamples, pts );
			memset( f->data(), 0, nSamples * bps );
			encodeAudioFrames.enqueue( f );
			++i;
		}
		
		while ( out->isRunning() )
			usleep( 1000 );
	}
	
	in->play( false );
	delete in;
	delete out;
    QVERIFY( ok	&& i == VIDEOTESTNFRAMES );
}



namespace {

// a short export of noise and silence
class Export
{
public:
	Export( int count ) : out( new OutputFF( &video, &audio ) ), count( count ) {
		profile.setVideoWidth( 1280 );
		profile.setVideoHeight( 720 );
		profile.setVideoSAR( 1 );
		profile.setVideoFrameRate( 25 );
		profile.setVideoFrameDuration( 40000 );
		profile.setAudioSampleRate( 48000 );
		profile.setAudioChannels( 2 );
		profile.setAudioFormat( Profile::SAMPLE_FMT_32F );
	}
	~Export() { delete out; }

	bool run( const QString &file ) {
		if ( !out->init( file, profile, 5, OutputFF::VCODEC_H264, "default", (count - 1.5) * 40000 ) )
			return false;
		qsrand( 1 );
		for ( int i = 0; i < count; ++i ) {
			Frame *v = new Frame( &pool ), *a = new Frame( &pool );
			v->profile = profile;
			v->setVideoFrame( Frame::YUV420P, 1280, 720, 1, false, false, i * 40000, 40000 );
			for ( int k = 0; k < 1280 * 720 * 3 / 2; ++k )
				v->data()[k] = qrand();
			a->profile = profile;
			a->setAudioFrame( 2, 48000, 4, 1920, i * 40000 );
			memset( a->data(), 0, 1920 * 8 );
			video.enqueue( v );
			audio.enqueue( a );
		}
		out->startEncode( false );
		return out->wait( 30000 );
	}

	// the encoded frames come back here
	MQueue<Frame*> video, audio, pool;
	Profile profile;
	OutputFF *out;
	int count;
};

}



void TestOutputFF::writtenFile()
{
	// a name the Latin-1 of old would spoil
	QString file = QDir::currentPath() + QString::fromUtf8( "/vidéo été ĉ.mp4" );
	Export e( 50 );
	QVERIFY( e.run( file ) );
	QVERIFY( !e.out->failed() );
	QVERIFY( QFile::exists( file ) );

	AVFormatContext *ctx = NULL;
	QVERIFY( avformat_open_input( &ctx, file.toUtf8().constData(), NULL, NULL ) == 0 );
	QVERIFY( avformat_find_stream_info( ctx, NULL ) >= 0 );
	AVStream *v = ctx->streams[0], *a = ctx->streams[1];
	// the colors are told
	QCOMPARE( (int)v->codecpar->color_space, (int)AVCOL_SPC_BT709 );
	QCOMPARE( (int)v->codecpar->color_primaries, (int)AVCOL_PRI_BT709 );
	QCOMPARE( (int)v->codecpar->color_trc, (int)AVCOL_TRC_BT709 );
	QCOMPARE( (int)v->codecpar->color_range, (int)AVCOL_RANGE_MPEG );
	// the last image lasts as long as the others
	QCOMPARE( qRound( v->duration * av_q2d( v->time_base ) * 1000 ), 2000 );
	// all the samples are there, to the last one
	qint64 end = 0;
	AVPacket *pkt = av_packet_alloc();
	while ( av_read_frame( ctx, pkt ) >= 0 ) {
		if ( pkt->stream_index == a->index )
			end = qMax( end, (qint64)(pkt->pts + pkt->duration) );
		av_packet_unref( pkt );
	}
	av_packet_free( &pkt );
	QCOMPARE( av_rescale_q( end, a->time_base, (AVRational){ 1, 48000 } ), (qint64)(50 * 1920) );
	avformat_close_input( &ctx );
}



void TestOutputFF::diskFull()
{
#ifndef Q_OS_UNIX
	QSKIP( "needs a limit on the size of files" );
#else
	// writing beyond the limit fails as on a full disk
	struct rlimit old, small;
	getrlimit( RLIMIT_FSIZE, &old );
	small = old;
	small.rlim_cur = 300000;
	signal( SIGXFSZ, SIG_IGN );
	setrlimit( RLIMIT_FSIZE, &small );
	Export e( 50 );
	bool done = e.run( "full.mp4" );
	setrlimit( RLIMIT_FSIZE, &old );
	signal( SIGXFSZ, SIG_DFL );
	QVERIFY( done );
	QVERIFY( e.out->failed() );

	// and the next export starts afresh
	Export next( 5 );
	QVERIFY( next.run( "next.mp4" ) );
	QVERIFY( !next.out->failed() );
#endif
}



void TestOutputFF::onlyEncodersWhichWork()
{
	FFmpegCommon *ff = FFmpegCommon::getGlobalInstance();
	ff->initFFmpeg();
	Export e( 1 );
	QStringList h264 = ff->getH264Codecs(), hevc = ff->getHevcCodecs();
	QVERIFY( h264.contains( "default" ) && hevc.contains( "default" ) );
	foreach ( const QString &name, h264 )
		QVERIFY2( e.out->init( "codec.mp4", e.profile, 5, OutputFF::VCODEC_H264, name, 0 ), qPrintable( name ) );
	foreach ( const QString &name, hevc )
		QVERIFY2( e.out->init( "codec.mkv", e.profile, 3, OutputFF::VCODEC_HEVC, name, 0 ), qPrintable( name ) );
}



void TestOutputFF::sourcesAreNotWrittenOver()
{
	QVERIFY( QFile::copy( "test.mp4", "source.mp4" ) );
	QVERIFY( QFile::link( "source.mp4", "link.mp4" ) );
	Profile profile;
	MQueue<Frame*> audio, video;
	RenderingDialog dialog( NULL, profile, 0, MICROSECOND, &audio, &video );
	dialog.setSourceFiles( QStringList() << QDir::currentPath() + "/source.mp4" );
	QVERIFY( dialog.isSourceFile( "source.mp4" ) );
	QVERIFY( dialog.isSourceFile( "./link.mp4" ) );
	QVERIFY( !dialog.isSourceFile( "test.mp4" ) );
	QVERIFY( !dialog.isSourceFile( "not there.mp4" ) );
}

