#include <QApplication>
#include "gui/ask.h"
#include <QFileInfo>
#include <QDir>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileSystemModel>
#include <QLocale>
#include <QMessageBox>
#include <QStyle>

#include "renderingdialog.h"
#include "appconfig.h"

namespace {

class SimpleFileIconProvider : public QFileIconProvider
{
public:
	QIcon icon( const QFileInfo &info ) const override
	{
		if ( info.isDir() )
			return QApplication::style()->standardIcon( QStyle::SP_DirIcon );
		return QApplication::style()->standardIcon( QStyle::SP_FileIcon );
	}
	QIcon icon( IconType type ) const override
	{
		switch ( type ) {
			case Folder:
				return QApplication::style()->standardIcon( QStyle::SP_DirIcon );
			case File:
			default:
				return QApplication::style()->standardIcon( QStyle::SP_FileIcon );
		}
	}
};

void configureFileDialog( QFileDialog &dialog )
{
	dialog.setOption( QFileDialog::DontUseNativeDialog, true );
	dialog.setOption( QFileDialog::DontUseCustomDirectoryIcons, true );
	dialog.setViewMode( QFileDialog::Detail );
	QFileSystemModel *model = dialog.findChild<QFileSystemModel*>();
	if ( model )
		model->setIconProvider( new SimpleFileIconProvider );
}

}



RenderingDialog::RenderingDialog( QWidget *parent, Profile prof, double playhead, 
								double sceneLen, MQueue<Frame*> *af, MQueue<Frame*> *vf )
	: QDialog( parent ),
	playheadPts( playhead ),
	encodeStartPts( 0 ),
	encodeLength( sceneLen ),
	timelineLength( sceneLen ),
	zoneStart( 0 ),
	zoneEnd( 0 ),
	profile( prof ),
	encoderRunning( false ),
	cancelled( false )
{
	setupUi( this );
	cancelBtn->hide();
	etaLab->setWordWrap( true );
	
	widthSpin->setRange( 64, MAXPROJECTWIDTH );
	widthSpin->setSingleStep( 2 );
	heightSpin->setRange( 64, MAXPROJECTHEIGHT );
	heightSpin->setSingleStep( 2 );

	widthSpin->setValue(prof.getVideoWidth());
	heightSpin->setValue(prof.getVideoHeight());
	
	h264RadBtn->setChecked( true );
	timelineRadBtn->setChecked(true);
	zoneRadBtn->setEnabled( false );
	zoneRadBtn->setToolTip( tr("Mark it on the timeline with the I and O keys.") );
	cancelBtn->setFocus();
	
	FFmpegCommon::getGlobalInstance()->initFFmpeg();
	hevcCodecCb->addItems(FFmpegCommon::getGlobalInstance()->getHevcCodecs());
	h264CodecCb->addItems(FFmpegCommon::getGlobalInstance()->getH264Codecs());

	rateModeCombo->addItems( QStringList() << tr("Constant quality") << tr("Bit rate") );
	qualityCombo->addItems( QStringList() << tr("Very high") << tr("High") << tr("Medium") << tr("Low") );
	qualityCombo->setCurrentIndex( OutputFF::QUALITY_HIGH );
	speedCombo->addItems( QStringList() << tr("Fast") << tr("Normal") << tr("Slow") );
	speedCombo->setToolTip( tr("A slower encoding gives a smaller file.") );
	speedCombo->setCurrentIndex( OutputFF::SPEED_NORMAL );
	foreach ( int rate, QList<int>() << 128 << 192 << 256 << 320 )
		audioRateCombo->addItem( QString( "%1 kb/s" ).arg( rate ), rate );
	audioRateCombo->setCurrentIndex( 1 );

	videoCodecSelected(0);
	rateModeChanged( rateModeCombo->currentIndex() );
	
	out = new OutputFF( vf, af );
	connect( out, SIGNAL(finished()), this, SLOT(outputFinished()) );
	connect( out, SIGNAL(showFrame(Frame*)), this, SLOT(frameEncoded(Frame*)) );
	
	connect( openBtn, SIGNAL(clicked()), this, SLOT(openFile()) );
	connect( renderBtn, SIGNAL(clicked()), this, SLOT(startRender()) );
	connect( cancelBtn, SIGNAL(clicked()), this, SLOT(canceled()) );
	
	connect( heightSpin, SIGNAL(valueChanged(int)), this, SLOT(heightChanged(int)) );
	
	connect( buttonGroup, SIGNAL(buttonClicked(int)), this, SLOT(videoCodecSelected(int)) );
	connect( rateModeCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(rateModeChanged(int)) );

	restoreChoices();
}



RenderingDialog::~RenderingDialog()
{
	delete out;
}



void RenderingDialog::setZone( double start, double end )
{
	zoneStart = start;
	zoneEnd = end;
	zoneRadBtn->setText( tr("&Marked zone (%1 - %2, duration %3)")
		.arg( timeText( start ) ).arg( timeText( end ) ).arg( timeText( end - start ) ) );
	zoneRadBtn->setToolTip( "" );
	zoneRadBtn->setEnabled( true );
	zoneRadBtn->setChecked( true );
}



// as on the ruler of the timeline: hours, minutes, seconds and frames
QString RenderingDialog::timeText( double pts ) const
{
	qint64 frames = qRound64( pts / profile.getVideoFrameDuration() );
	int rate = qRound( profile.getVideoFrameRate() );
	QTime time = QTime( 0, 0 ).addMSecs( (frames / rate) * 1000 );
	return QString( "%1.%2" ).arg( time.toString( "hh:mm:ss" ) ).arg( frames % rate, 2, 10, QChar('0') );
}



void RenderingDialog::videoCodecSelected(int id)
{
	Q_UNUSED(id);
	double brRatio = 1.0;
	if (mpeg2RadBtn->isChecked())
		brRatio = 2.0;
	else if (hevcRadBtn->isChecked())
		brRatio = 0.5;
	videoRateSpin->setValue(qRound(0.12 * brRatio * widthSpin->value() * heightSpin->value() * profile.getVideoFrameRate() / 1000000));
	// the MPEG2 encoder has no speed to choose
	speedCombo->setEnabled( !mpeg2RadBtn->isChecked() );
}



void RenderingDialog::rateModeChanged( int mode )
{
	qualityCombo->setVisible( mode == 0 );
	videoRateSpin->setVisible( mode == 1 );
}



void RenderingDialog::saveChoices()
{
	AppConfig config;
	config.beginGroup( "render" );
	config.setValue( "codec", mpeg2RadBtn->isChecked() ? "mpeg2" : (hevcRadBtn->isChecked() ? "hevc" : "h264") );
	config.setValue( "h264Encoder", h264CodecCb->currentText() );
	config.setValue( "hevcEncoder", hevcCodecCb->currentText() );
	config.setValue( "rateMode", rateModeCombo->currentIndex() );
	config.setValue( "quality", qualityCombo->currentIndex() );
	config.setValue( "speed", speedCombo->currentIndex() );
	config.setValue( "audioRate", audioRateCombo->currentData() );
	// the size and the bit rate only mean something for this size of project
	config.setValue( "projectSize", QSize( profile.getVideoWidth(), profile.getVideoHeight() ) );
	config.setValue( "height", heightSpin->value() );
	config.setValue( "videoRate", videoRateSpin->value() );
	config.setValue( "file", filenameLE->text() );
}



void RenderingDialog::restoreChoices()
{
	AppConfig config;
	config.beginGroup( "render" );
	if ( !config.contains( "codec" ) )
		return;

	QString codec = config.value( "codec" ).toString();
	(codec == "mpeg2" ? mpeg2RadBtn : (codec == "hevc" ? hevcRadBtn : h264RadBtn))->setChecked( true );
	// an encoder may be gone, with another graphics card
	h264CodecCb->setCurrentIndex( qMax( 0, h264CodecCb->findText( config.value( "h264Encoder" ).toString() ) ) );
	hevcCodecCb->setCurrentIndex( qMax( 0, hevcCodecCb->findText( config.value( "hevcEncoder" ).toString() ) ) );
	rateModeCombo->setCurrentIndex( qBound( 0, config.value( "rateMode" ).toInt(), 1 ) );
	qualityCombo->setCurrentIndex( qBound( 0, config.value( "quality" ).toInt(), qualityCombo->count() - 1 ) );
	speedCombo->setCurrentIndex( qBound( 0, config.value( "speed" ).toInt(), speedCombo->count() - 1 ) );
	audioRateCombo->setCurrentIndex( qMax( 0, audioRateCombo->findData( config.value( "audioRate" ).toInt() ) ) );

	videoCodecSelected( 0 );
	if ( config.value( "projectSize" ).toSize() == QSize( profile.getVideoWidth(), profile.getVideoHeight() ) ) {
		heightSpin->setValue( config.value( "height" ).toInt() );
		videoRateSpin->setValue( config.value( "videoRate" ).toInt() );
	}

	QString file = config.value( "file" ).toString();
	if ( !file.isEmpty() && QFileInfo( file ).dir().exists() )
		filenameLE->setText( file );
}



void RenderingDialog::heightChanged( int val )
{
	if (val % 2) {
		++val;
	}
	
	int w = (double)profile.getVideoWidth() * (double)val / (double)profile.getVideoHeight();
	if (w % 2) {
		++w;
	}
	widthSpin->setValue(w);
	heightSpin->setValue(val);
	
	videoCodecSelected(0);
}



// The path of the output without the extension which is replaced by the one of the format. What follows the last point is
// an extension only if it is one of a video file: "clip_v1.2" is a name.
QString RenderingDialog::withoutExtension( const QString &path )
{
	static const QStringList known = QStringList() << "mp4" << "mkv" << "mpg" << "mpeg" << "m4v" << "mov" << "avi" << "ts" << "webm" << "mts";
	QFileInfo fi( path );
	QString suffix = fi.suffix();
	QString result = fi.absoluteFilePath();
	if ( !suffix.isEmpty() && known.contains( suffix.toLower() ) )
		result.truncate( result.length() - suffix.length() - 1 );
	return result;
}



void RenderingDialog::openFile()
{
	QFileDialog dialog( this, tr("Render to file") );
	dialog.setAcceptMode( QFileDialog::AcceptSave );
	configureFileDialog( dialog );
	if ( dialog.exec() != QDialog::Accepted )
		return;
	QString file = dialog.selectedFiles().value( 0 );
	if ( !file.isEmpty() ) {
		filenameLE->setText( withoutExtension( file ) );
	}
}



void RenderingDialog::startRender()
{	
	bool zone = zoneRadBtn->isChecked();
	// where what is exported ends, after its last picture
	double end = zone ? zoneEnd : timelineLength;
	if ( playheadRadBtn->isChecked() ) {
		// a whole number of pictures
		double frames = qRound64( (double)durationSpin->value() * MICROSECOND / profile.getVideoFrameDuration() );
		end = qMin( end, playheadPts + frames * profile.getVideoFrameDuration() );
	}
	// the encoder stops after the first picture past this: the last one
	double endPts = end - profile.getVideoFrameDuration() * 3.0 / 2.0;
	
	encodeLength = timelineLength;
	encodeStartPts = 0;
	if ( zone ) {
		encodeLength = zoneEnd - zoneStart;
		encodeStartPts = zoneStart;
	}
	else if ( playheadRadBtn->isChecked() || playheadToEndRadBtn->isChecked() ) {
		encodeLength = endPts + profile.getVideoFrameDuration() * 3.0 / 2.0;
		encodeLength -= playheadPts;
		encodeStartPts = playheadPts;
	}
	
	QFileInfo fi( filenameLE->text() );
	QString filePath = withoutExtension( filenameLE->text() );
	// nothing between the start and the end: no picture to make, and an estimate of the time which would be infinite
	if ( encodeLength <= 0 ) {
		QMessageBox::warning( this, tr("Error"), tr("There is nothing to export in this range.") );
		return;
	}
	if ( !fi.dir().exists() || fi.fileName().isEmpty() ) {
		QMessageBox::warning( this, tr("Error"), tr("Invalid file name.") );
		return;
	}

	int vcodec = OutputFF::VCODEC_H264;
	QString vcodecName = h264CodecCb->currentText();
	if (mpeg2RadBtn->isChecked()) {
		vcodec = OutputFF::VCODEC_MPEG2;
		vcodecName = "";
		filePath += ".mpg";
	}
	else if (hevcRadBtn->isChecked()) {
		vcodec = OutputFF::VCODEC_HEVC;
		vcodecName = hevcCodecCb->currentText();
		filePath += ".mkv";
	}
	else {
		filePath += ".mp4";
	}

	if ( isSourceFile( filePath ) ) {
		QMessageBox::warning( this, tr("Error"),
			tr("The file %1 is a source of the project, choose another name.").arg( QFileInfo( filePath ).fileName() ) );
		return;
	}

	QFileInfo fi2( filePath );
	if ( fi2.exists() && QMessageBox::Yes != ask( this, tr("Warning"),
		tr("The file %1 exists, do you want to overwrite it?").arg(fi2.fileName()), QMessageBox::Yes | QMessageBox::No ) )
	{
		return;
	}
	
	
	Profile p = profile;
	p.setVideoWidth(widthSpin->value());
	p.setVideoHeight(heightSpin->value());

	EncodeSettings settings;
	settings.quality = rateModeCombo->currentIndex() == 0 ? qualityCombo->currentIndex() : -1;
	settings.speed = speedCombo->currentIndex();
	settings.audioRate = audioRateCombo->currentData().toInt();

	if ( !out->init( filePath, p, videoRateSpin->value(), vcodec, vcodecName, endPts, settings ) ) {
		QMessageBox::warning( this, tr("Error"), tr("Could not setup encoder.") );
		return;
	}
	
	saveChoices();
	outputFile = filePath;
	cancelled = false;
	encoderRunning = true;
	etaLab->setText( "" );
	enableUI( false );
	eta.start();
	QSize outputSize = QSize(0, 0);
	if (profile.getVideoHeight() != heightSpin->value()) {
		outputSize = QSize(widthSpin->value(), heightSpin->value());
	}
	emit renderStarted( encodeStartPts, outputSize );
}



bool RenderingDialog::isSourceFile( const QString &file ) const
{
	// empty for a file which doesn't exist, links followed otherwise
	QString path = QFileInfo( file ).canonicalFilePath();
	if ( path.isEmpty() )
		return false;
	foreach ( const QString &source, sourceFiles ) {
		if ( QFileInfo( source ).canonicalFilePath() == path )
			return true;
	}
	return false;
}



void RenderingDialog::frameEncoded( Frame *f )
{
	double prc = (f->pts() - encodeStartPts) * 100.0 / encodeLength;
	double elapsed = eta.elapsed();
	double still = (elapsed * 100.0 / prc) - elapsed;
	QString s = tr("Remaining time:");
	s += "  " + QTime( 0, 0, 0 ).addMSecs( still ).toString("hh:mm:ss");
	etaLab->setText( s );
	progressBar->setValue( prc );
	emit showFrame( f );
}



void RenderingDialog::timelineReady()
{
	out->startEncode();
}



void RenderingDialog::timelineEnded()
{
	// the pictures after the last one it was waiting for will not come
	if ( encoderRunning )
		out->endOfInput();
}



void RenderingDialog::outputFinished()
{
	if ( !conclude() )
		QMessageBox::warning( this, tr("Error"), tr("The export failed, the incomplete file has been removed. Check the free space on the disk.") );
}



bool RenderingDialog::conclude()
{
	emit renderFinished( playheadPts );
	enableUI( true );
	encoderRunning = false;

	if ( out->failed() ) {
		removeOutput();
		etaLab->setText( "" );
		return false;
	}
	if ( cancelled ) {
		removeOutput();
		etaLab->setText( tr("Export cancelled.") );
		return true;
	}

	progressBar->setValue( progressBar->maximum() );
	QFileInfo file( outputFile );
	etaLab->setText( tr("Export finished: %1, %2, in %3.").arg( file.fileName() )
		.arg( QLocale().formattedDataSize( file.size() ) )
		.arg( QTime( 0, 0, 0 ).addMSecs( eta.elapsed() ).toString( "hh:mm:ss" ) ) );
	// in case the user is looking at something else
	QApplication::alert( this );
	return true;
}



void RenderingDialog::removeOutput()
{
	if ( QFileInfo( outputFile ).isFile() )
		QFile::remove( outputFile );
}



void RenderingDialog::canceled()
{
	if ( QMessageBox::Yes != ask( this, tr("Warning"),
		tr("Do you really want to cancel?"), QMessageBox::Yes | QMessageBox::No ) )
	{
		return;
	}

	if ( !encoderRunning )
		done( QDialog::Rejected );
	else
		abortRender();
}



void RenderingDialog::abortRender()
{
	cancelled = true;
	out->cancel();
	encoderRunning = false;
}



void RenderingDialog::enableUI( bool b )
{
	h264RadBtn->setEnabled( b );
	mpeg2RadBtn->setEnabled( b );
	hevcRadBtn->setEnabled( b );
	filenameLE->setEnabled( b );
	timelineRadBtn->setEnabled( b );
	zoneRadBtn->setEnabled( b && zoneEnd > zoneStart );
	playheadRadBtn->setEnabled( b );
	playheadToEndRadBtn->setEnabled( b );
	durationSpin->setEnabled( b );
	renderBtn->setEnabled( b );
	openBtn->setEnabled( b );
	videoRateSpin->setEnabled( b );
	progressBar->setValue( 0 );
	heightSpin->setEnabled( b );
	hevcCodecCb->setEnabled( b );
	h264CodecCb->setEnabled( b );
	rateModeCombo->setEnabled( b );
	qualityCombo->setEnabled( b );
	speedCombo->setEnabled( b && !mpeg2RadBtn->isChecked() );
	audioRateCombo->setEnabled( b );
	if (b) {
		cancelBtn->hide();
	}
	else {
		cancelBtn->show();
	}
}



void RenderingDialog::done( int r )
{
	if ( encoderRunning )
		return;
	
	QDialog::done( r );
}
