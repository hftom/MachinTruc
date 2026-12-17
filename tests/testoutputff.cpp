#include <unistd.h>
#include <QRandomGenerator>

#include "input/input_ff.h"
#include "output/output_ff.h"

#include <QSignalSpy>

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
		if ( !out->init( file, profile, 5, vcodec, encoder, (count - 1.5) * 40000, settings ) )
			return false;
		feed();
		out->startEncode( false );
		return out->wait( 30000 );
	}

	// queues the pictures and the sound to be encoded
	void feed() {
		QRandomGenerator rng( 1 ); // the same noise each time
		for ( int i = 0; i < count; ++i ) {
			Frame *v = new Frame( &pool ), *a = new Frame( &pool );
			v->profile = profile;
			v->setVideoFrame( Frame::YUV420P, 1280, 720, 1, false, false, (first + i) * 40000, 40000 );
			// coarse noise, which costs more or less to encode as it is asked
			for ( int y = 0; y < 720; ++y ) {
				for ( int x = 0; x < 1280; ++x )
					v->data()[y * 1280 + x] = noisy ? (x / 8 * 37 + y / 8 * 91 + i * 5 + (int)rng.bounded( 24 )) : (uint8_t)rng.generate();
			}
			memset( v->data() + 1280 * 720, 128, 1280 * 720 / 2 );
			a->profile = profile;
			a->setAudioFrame( 2, 48000, 4, 1920, (first + i) * 40000 );
			float *samples = (float*)a->data();
			for ( int k = 0; k < 1920 * 2; ++k )
				samples[k] = sound ? ((int)rng.bounded( 2000 ) - 1000) / 4000.0 : 0;
			video.enqueue( v );
			audio.enqueue( a );
		}
	}

	// the encoded frames come back here
	MQueue<Frame*> video, audio, pool;
	Profile profile;
	OutputFF *out;
	int count;
	// the number of the first picture
	int first = 0;
	int vcodec = OutputFF::VCODEC_H264;
	QString encoder = "default";
	EncodeSettings settings;
	bool noisy = false, sound = false;
};

int packetCount( const QString &file, int stream )
{
	AVFormatContext *ctx = NULL;
	if ( avformat_open_input( &ctx, file.toUtf8().constData(), NULL, NULL ) != 0 )
		return -1;
	int count = 0;
	AVPacket *packet = av_packet_alloc();
	while ( av_read_frame( ctx, packet ) >= 0 ) {
		if ( packet->stream_index == stream )
			++count;
		av_packet_unref( packet );
	}
	av_packet_free( &packet );
	avformat_close_input( &ctx );
	return count;
}

qint64 packetBytes( const QString &file, int stream )
{
	AVFormatContext *ctx = NULL;
	if ( avformat_open_input( &ctx, file.toUtf8().constData(), NULL, NULL ) != 0 )
		return 0;
	qint64 bytes = 0;
	AVPacket *pkt = av_packet_alloc();
	while ( av_read_frame( ctx, pkt ) >= 0 ) {
		if ( pkt->stream_index == stream )
			bytes += pkt->size;
		av_packet_unref( pkt );
	}
	av_packet_free( &pkt );
	avformat_close_input( &ctx );
	return bytes;
}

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



// The pictures do not always tell where the end is: the last one asked may never come, and
// there may be less sound than pictures. Told that the input is over, the encoder ends
// with what it has, instead of waiting for ever.
void TestOutputFF::endsWhenTheInputEnds()
{
	Export e( 10 );
	// an end that the pictures never reach
	QVERIFY( e.out->init( "input-ends.mp4", e.profile, 5, e.vcodec, e.encoder, 1e12, e.settings ) );
	e.feed();
	// three less sounds than pictures
	for ( int i = 0; i < 3; ++i )
		e.audio.dequeue()->release();
	e.out->startEncode( false );
	QTest::qWait( 300 );
	QVERIFY( e.out->isRunning() );

	e.out->endOfInput();
	bool ended = e.out->wait( 10000 );
	if ( !ended )
		e.out->cancel();
	QVERIFY2( ended, "the encoder waits for what is not coming" );
	QVERIFY( !e.out->failed() );
	// every picture is in the file
	QCOMPARE( packetCount( "input-ends.mp4", 0 ), 10 );
}



void TestOutputFF::exportOfTheMarkedZone()
{
	Export e( 25 );
	RenderingDialog dialog( NULL, e.profile, 0, 25 * 40000, &e.audio, &e.video );
	disconnect( dialog.out, 0, &dialog, 0 );
	QVERIFY( !dialog.zoneRadBtn->isEnabled() );
	// ten pictures, the sixth to the fifteenth
	dialog.setZone( 5 * 40000, 15 * 40000 );
	QVERIFY( dialog.zoneRadBtn->isEnabled() && dialog.zoneRadBtn->isChecked() );
	QVERIFY2( dialog.zoneRadBtn->text().contains( "00:00:00.05" ), qPrintable( dialog.zoneRadBtn->text() ) );
	dialog.h264RadBtn->setChecked( true );
	dialog.h264CodecCb->setCurrentIndex( 0 );
	dialog.heightSpin->setValue( 720 );
	QSignalSpy started( &dialog, SIGNAL(renderStarted(double, QSize)) );
	QFile::remove( "zone.mp4" );
	dialog.filenameLE->setText( QDir::currentPath() + "/zone" );
	dialog.startRender();
	QCOMPARE( started.count(), 1 );
	QCOMPARE( started[0][0].toDouble(), 5 * 40000.0 );
	// what the timeline sends from there
	e.first = 5;
	e.count = 20;
	e.feed();
	dialog.timelineReady();
	QVERIFY( dialog.out->wait( 30000 ) );
	QVERIFY( dialog.conclude() );
	QCOMPARE( packetCount( "zone.mp4", 0 ), 10 );
	QVERIFY( dialog.zoneRadBtn->isEnabled() );
}



void TestOutputFF::exportFromThePlayhead()
{
	// two seconds of timeline, the playhead on the sixth picture
	Export e( 50 );
	RenderingDialog dialog( NULL, e.profile, 5 * 40000, 50 * 40000, &e.audio, &e.video );
	disconnect( dialog.out, 0, &dialog, 0 );
	dialog.h264RadBtn->setChecked( true );
	dialog.h264CodecCb->setCurrentIndex( 0 );
	dialog.heightSpin->setValue( 720 );
	e.first = 5;
	e.count = 45;
	auto pictures = [&]( const QString &name ) {
		QFile::remove( name + ".mp4" );
		dialog.filenameLE->setText( QDir::currentPath() + "/" + name );
		dialog.startRender();
		e.feed();
		dialog.timelineReady();
		if ( !dialog.out->wait( 30000 ) || !dialog.conclude() )
			return -1;
		// what has not been taken
		while ( !e.video.queueEmpty() )
			delete e.video.dequeue();
		while ( !e.audio.queueEmpty() )
			delete e.audio.dequeue();
		return packetCount( name + ".mp4", 0 );
	};

	dialog.playheadRadBtn->setChecked( true );
	dialog.durationSpin->setValue( 1 );
	QCOMPARE( pictures( "second" ), 25 );
	// longer than what is left
	dialog.durationSpin->setValue( 10 );
	QCOMPARE( pictures( "longer" ), 45 );
	dialog.playheadToEndRadBtn->setChecked( true );
	QCOMPARE( pictures( "toend" ), 45 );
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



void TestOutputFF::qualityLevels_data()
{
	QTest::addColumn<int>( "vcodec" );
	QTest::addColumn<QString>( "encoder" );
	FFmpegCommon *ff = FFmpegCommon::getGlobalInstance();
	ff->initFFmpeg();
	foreach ( const QString &name, ff->getH264Codecs() )
		QTest::newRow( qPrintable( "h264 " + name ) ) << (int)OutputFF::VCODEC_H264 << name;
	foreach ( const QString &name, ff->getHevcCodecs() )
		QTest::newRow( qPrintable( "hevc " + name ) ) << (int)OutputFF::VCODEC_HEVC << name;
	QTest::newRow( "mpeg2" ) << (int)OutputFF::VCODEC_MPEG2 << QString();
}



// the better the quality, the larger the file, with every encoder and speed
void TestOutputFF::qualityLevels()
{
	QFETCH( int, vcodec );
	QFETCH( QString, encoder );
	QString file = vcodec == OutputFF::VCODEC_HEVC ? "q.mkv" : (vcodec == OutputFF::VCODEC_MPEG2 ? "q.mpg" : "q.mp4");
	qint64 previous = 0;
	for ( int level = OutputFF::QUALITY_LOW; level >= OutputFF::QUALITY_VERYHIGH; --level ) {
		Export e( 15 );
		e.vcodec = vcodec;
		e.encoder = encoder;
		e.noisy = true;
		e.settings.quality = level;
		e.settings.speed = level % 3;
		QVERIFY( e.run( file ) );
		QVERIFY( !e.out->failed() );
		qint64 bytes = packetBytes( file, 0 );
		QVERIFY2( bytes > previous * 1.1, qPrintable( QString( "level %1: %2 after %3" ).arg( level ).arg( bytes ).arg( previous ) ) );
		previous = bytes;
	}
}



// the two color planes are not handed over the same way to every encoder
void TestOutputFF::colorsKeepTheirPlace()
{
	FFmpegCommon *ff = FFmpegCommon::getGlobalInstance();
	ff->initFFmpeg();
	foreach ( const QString &name, ff->getH264Codecs() ) {
		Export e( 5 );
		e.encoder = name;
		e.profile.setVideoFrameRate( 25 );
		QVERIFY( e.out->init( "c.mp4", e.profile, 20, e.vcodec, e.encoder, 3.5 * 40000, e.settings ) );
		e.feed();
		for ( int i = 0; i < e.video.count(); ++i ) {
			Frame *f = e.video.at( i );
			memset( f->data() + 1280 * 720, 90, 640 * 360 );
			memset( f->data() + 1280 * 720 + 640 * 360, 200, 640 * 360 );
		}
		e.out->startEncode( false );
		QVERIFY( e.out->wait( 30000 ) );

		AVFormatContext *ctx = NULL;
		QCOMPARE( avformat_open_input( &ctx, "c.mp4", NULL, NULL ), 0 );
		QVERIFY( avformat_find_stream_info( ctx, NULL ) >= 0 );
		const AVCodec *codec = avcodec_find_decoder( AV_CODEC_ID_H264 );
		AVCodecContext *dec = avcodec_alloc_context3( codec );
		avcodec_parameters_to_context( dec, ctx->streams[0]->codecpar );
		QVERIFY( avcodec_open2( dec, codec, NULL ) >= 0 );
		AVPacket *packet = av_packet_alloc();
		AVFrame *picture = av_frame_alloc();
		bool decoded = false;
		while ( !decoded && av_read_frame( ctx, packet ) >= 0 ) {
			if ( packet->stream_index == 0 && avcodec_send_packet( dec, packet ) >= 0 )
				decoded = avcodec_receive_frame( dec, picture ) >= 0;
			av_packet_unref( packet );
		}
		if ( !decoded && avcodec_send_packet( dec, NULL ) >= 0 )
			decoded = avcodec_receive_frame( dec, picture ) >= 0;
		int u = -1, v = -1;
		if ( decoded && picture->format == AV_PIX_FMT_YUV420P ) {
			u = picture->data[1][180 * picture->linesize[1] + 320];
			v = picture->data[2][180 * picture->linesize[2] + 320];
		}
		av_frame_free( &picture );
		av_packet_free( &packet );
		avcodec_free_context( &dec );
		avformat_close_input( &ctx );
		QVERIFY2( qAbs( u - 90 ) < 8 && qAbs( v - 200 ) < 8, qPrintable( QString( "%1: U %2, V %3" ).arg( name ).arg( u ).arg( v ) ) );
	}
}



// the Quick Sync of the old GPUs has the low power encoder only, which is asked for first
void TestOutputFF::encodersAreTriedInOrder()
{
	QCOMPARE( FFmpegCommon::encoderAttempts( "h264_qsv" ), 2 );
	QCOMPARE( FFmpegCommon::encoderAttempts( "hevc_qsv" ), 2 );
	QCOMPARE( FFmpegCommon::encoderAttempts( "libx264" ), 1 );
	QCOMPARE( FFmpegCommon::encoderAttempts( "h264_nvenc" ), 1 );

	const AVCodec *codec = avcodec_find_encoder_by_name( "h264_qsv" );
	if ( !codec )
		QSKIP( "this FFmpeg has no Quick Sync" );
	int64_t low[2];
	for ( int attempt = 0; attempt < 2; ++attempt ) {
		AVCodecContext *ctx = avcodec_alloc_context3( codec );
		QVERIFY( ctx );
		FFmpegCommon::prepareEncoder( ctx, "h264_qsv", attempt );
		QVERIFY( av_opt_get_int( ctx->priv_data, "low_power", 0, &low[attempt] ) >= 0 );
		avcodec_free_context( &ctx );
	}
	QCOMPARE( (int)low[0], 1 );
	QVERIFY( low[1] != 1 );
}



// an encoder of the GPU which does not open on this machine does not fail the export
void TestOutputFF::hardwareEncoderFallsBackToSoftware()
{
	// the one for the boards with a hardware codec, which has no device here; if it opens, it is as good
	const char *names[] = { "h264_v4l2m2m", "h264_nvenc", "h264_amf", "h264_qsv" };
	int tried = 0;
	for ( const char *name : names ) {
		if ( !avcodec_find_encoder_by_name( name ) )
			continue;
		++tried;
		Export e( 8 );
		e.encoder = name;
		QVERIFY2( e.run( "fallback.mp4" ), name );
		QVERIFY2( !e.out->failed(), name );
		QVERIFY2( packetCount( "fallback.mp4", 0 ) >= 7, name );
		AVFormatContext *ctx = NULL;
		QCOMPARE( avformat_open_input( &ctx, "fallback.mp4", NULL, NULL ), 0 );
		QCOMPARE( (int)ctx->streams[0]->codecpar->codec_id, (int)AV_CODEC_ID_H264 );
		avformat_close_input( &ctx );
	}
	if ( !tried )
		QSKIP( "no hardware encoder in this FFmpeg" );
}



void TestOutputFF::audioBitRate()
{
	qint64 bytes[2];
	for ( int i = 0; i < 2; ++i ) {
		Export e( 50 );
		e.sound = true;
		e.settings.audioRate = i ? 320 : 128;
		QVERIFY( e.run( "a.mp4" ) );
		bytes[i] = packetBytes( "a.mp4", 1 );
	}
	// two seconds
	QVERIFY2( bytes[0] > 20000 && bytes[0] < 45000, qPrintable( QString::number( bytes[0] ) ) );
	QVERIFY2( bytes[1] > bytes[0] * 1.8, qPrintable( QString::number( bytes[1] ) ) );
}



void TestOutputFF::choicesAreRemembered()
{
	Profile profile;
	profile.setVideoWidth( 1280 );
	profile.setVideoHeight( 720 );
	profile.setVideoFrameRate( 25 );
	profile.setVideoFrameDuration( 40000 );
	MQueue<Frame*> audio, video;
	// a file which doesn't exist: no question would be asked
	QString file = QDir::currentPath() + "/remembered";
	QFile::remove( file + ".mkv" );
	{
		RenderingDialog dialog( NULL, profile, 0, MICROSECOND, &audio, &video );
		QCOMPARE( dialog.rateModeCombo->currentIndex(), 0 );
		QCOMPARE( dialog.qualityCombo->currentIndex(), (int)OutputFF::QUALITY_HIGH );
		dialog.hevcRadBtn->setChecked( true );
		dialog.videoCodecSelected( 0 );
		dialog.rateModeCombo->setCurrentIndex( 1 );
		dialog.videoRateSpin->setValue( 7 );
		dialog.qualityCombo->setCurrentIndex( 3 );
		dialog.speedCombo->setCurrentIndex( 2 );
		dialog.audioRateCombo->setCurrentIndex( 3 );
		dialog.heightSpin->setValue( 360 );
		dialog.videoRateSpin->setValue( 7 );
		dialog.filenameLE->setText( file );
		dialog.startRender();
		dialog.encoderRunning = false;
	}
	RenderingDialog again( NULL, profile, 0, MICROSECOND, &audio, &video );
	QVERIFY( again.hevcRadBtn->isChecked() );
	QCOMPARE( again.rateModeCombo->currentIndex(), 1 );
	QCOMPARE( again.videoRateSpin->value(), 7 );
	QCOMPARE( again.qualityCombo->currentIndex(), 3 );
	QCOMPARE( again.speedCombo->currentIndex(), 2 );
	QCOMPARE( again.audioRateCombo->currentData().toInt(), 320 );
	QCOMPARE( again.heightSpin->value(), 360 );
	QCOMPARE( again.widthSpin->value(), 640 );
	QCOMPARE( again.filenameLE->text(), file );

	// another size of project keeps its own size and bit rate
	profile.setVideoWidth( 1920 );
	profile.setVideoHeight( 1080 );
	RenderingDialog other( NULL, profile, 0, MICROSECOND, &audio, &video );
	QCOMPARE( other.heightSpin->value(), 1080 );
	QVERIFY( other.videoRateSpin->value() != 7 );
	QCOMPARE( other.qualityCombo->currentIndex(), 3 );
}



// what the dialog does when the encoder stops, without any message box
void TestOutputFF::endOfAnExport()
{
	Export e( 25 );
	e.noisy = true;
	RenderingDialog dialog( NULL, e.profile, 0, 25 * 40000, &e.audio, &e.video );
	// the dialog would show a message box after a failure
	disconnect( dialog.out, 0, &dialog, 0 );
	dialog.h264RadBtn->setChecked( true );
	dialog.h264CodecCb->setCurrentIndex( 0 );
	dialog.rateModeCombo->setCurrentIndex( 0 );
	dialog.heightSpin->setValue( 720 );

	auto start = [&]( const QString &name ) {
		QFile::remove( name + ".mp4" );
		dialog.filenameLE->setText( QDir::currentPath() + "/" + name );
		dialog.startRender();
		e.feed();
		dialog.timelineReady();
	};

	start( "finished" );
	QVERIFY( dialog.out->wait( 30000 ) );
	QVERIFY( dialog.conclude() );
	QVERIFY( QFile::exists( "finished.mp4" ) );
	QVERIFY2( dialog.etaLab->text().contains( "finished.mp4" ), qPrintable( dialog.etaLab->text() ) );
	QCOMPARE( dialog.progressBar->value(), 100 );

	// stopped while there is more to encode
	e.count = 5;
	start( "cancelled" );
	QTRY_VERIFY( e.video.queueEmpty() );
	QVERIFY( QFile::exists( "cancelled.mp4" ) );
	dialog.abortRender();
	QVERIFY( dialog.conclude() );
	QVERIFY( !QFile::exists( "cancelled.mp4" ) );
	QVERIFY( !dialog.etaLab->text().isEmpty() );

#ifdef Q_OS_UNIX
	struct rlimit old, small;
	getrlimit( RLIMIT_FSIZE, &old );
	small = old;
	small.rlim_cur = 300000;
	signal( SIGXFSZ, SIG_IGN );
	setrlimit( RLIMIT_FSIZE, &small );
	e.count = 25;
	start( "full" );
	bool stopped = dialog.out->wait( 30000 );
	setrlimit( RLIMIT_FSIZE, &old );
	signal( SIGXFSZ, SIG_DFL );
	QVERIFY( stopped );
	QVERIFY( !dialog.conclude() );
	QVERIFY( !QFile::exists( "full.mp4" ) );
#endif
}



// what follows the last point of a name is not always an extension
void TestOutputFF::outputNameKeepsWhatIsNotAnExtension()
{
	QCOMPARE( RenderingDialog::withoutExtension( "/tmp/clip_v1.2" ), QString( "/tmp/clip_v1.2" ) );
	QCOMPARE( RenderingDialog::withoutExtension( "/tmp/clip.mp4" ), QString( "/tmp/clip" ) );
	QCOMPARE( RenderingDialog::withoutExtension( "/tmp/Clip.MKV" ), QString( "/tmp/Clip" ) );
	QCOMPARE( RenderingDialog::withoutExtension( "/tmp/a.b.mpg" ), QString( "/tmp/a.b" ) );
	QCOMPARE( RenderingDialog::withoutExtension( "/tmp/plain" ), QString( "/tmp/plain" ) );
}
