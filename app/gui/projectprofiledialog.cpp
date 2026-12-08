#include <QDebug>
#include <QMessageBox>

#include "projectprofiledialog.h"
#include "projectfile.h"


typedef struct AudioPreset_ {
	int samplerate;
	int layout;
} AudioPreset;

typedef struct VideoPreset_ {
	int width;
	int height;
	QString ratio;
	int framerate; /*fpsPresets index*/
	int scanning;
} VideoPreset;

static const int nfpspresets = 8;
static const double fpsPresets[ nfpspresets ] = {
	24000. / 1001.,
	24,
	25,
	30000. / 1001.,
	30,
	50,
	60000. / 1001.,
	60
};

static const int nvpresets = 20;
static const VideoPreset vPresets[ nvpresets ] = {
	{ 1920, 1080, "16:9", 0, 0 },
	{ 1920, 1080, "16:9", 1, 0 },
	{ 1920, 1080, "16:9", 2, 0 },
	{ 1920, 1080, "16:9", 3, 0 },
	{ 1920, 1080, "16:9", 4, 0 },
	{ 1920, 1080, "16:9", 5, 0 },
	{ 1920, 1080, "16:9", 6, 0 },
	{ 1920, 1080, "16:9", 7, 0 },
	
	{ 1280, 720, "16:9", 0, 0 },
	{ 1280, 720, "16:9", 1, 0 },
	{ 1280, 720, "16:9", 2, 0 },
	{ 1280, 720, "16:9", 3, 0 },
	{ 1280, 720, "16:9", 4, 0 },
	{ 1280, 720, "16:9", 5, 0 },
	{ 1280, 720, "16:9", 6, 0 },
	{ 1280, 720, "16:9", 7, 0 },
	
	{ 720, 576, "16:9", 2, 0 },
	{ 720, 576, "4:3", 2, 0 },
	{ 720, 480, "16:9", 3, 0 },
	{ 720, 480, "4:3", 3, 0 }
};



ProjectProfileDialog::ProjectProfileDialog( QWidget *parent, Profile &p, int warn ) : QDialog( parent )
{
	Q_UNUSED(warn);
	setupUi( this );
	
	QString info = "<p>";
	info += tr("Select a profile for your project.");
	/*info += "<br>";
	if ( warn == WARNCHANGE ) {
		info += "<br><b>";
		info += tr("It's not recommended to change the video settings when you have already put some clips in the timeline.");
		info += "<br>";
		info += tr("It may introduce clips misalignement.");
		info += "</b>";
	}
	else if ( warn == WARNNEWCLIP ) {
		info += "<br>";
		info += tr("The default settings come from the clip you have dropped onto the timeline.");
		info += "<br><b><i>";
		info += tr("If you don't know what to choose, just click ok and play the timeline; if you are not satisfied, remove the clip and drop a new one.");
		info += "</i></b>";
	}*/
	info += "</p>";
	
	infoLab->setText( info );

	audioPresetLab->setEnabled( false );
	audioPresetCombo->setEnabled( false );
	layoutLab->setEnabled( false );
	layoutCombo->addItem( tr("Stereo") );
	layoutCombo->setEnabled( false );
	samplerateLab->setEnabled( false );
	samplerateSpinBox->setRange( 1000, 192000 );
	samplerateSpinBox->setSuffix( "Hz" );
	samplerateSpinBox->setValue( 48000 );
	samplerateSpinBox->setEnabled( false );

	videoPresetCombo->addItem( tr("Custom") );
	for ( int i = 0; i < nvpresets; ++i ) {
		videoPresetCombo->addItem( QString("%1x%2 - %3 - %4fps")
			.arg(vPresets[i].width)
			.arg(vPresets[i].height)
			.arg(vPresets[i].ratio)
			.arg( QString::number( fpsPresets[ vPresets[i].framerate ], 'f', 2 )  ) );
	}

	widthSpinBox->setRange( 64, MAXPROJECTWIDTH );
	widthSpinBox->setSingleStep( 2 );
	heightSpinBox->setRange( 64, MAXPROJECTHEIGHT );
	heightSpinBox->setSingleStep( 2 );
	
	ratioCombo->addItem( "16:9" );
	ratioCombo->addItem( "4:3" );
	ratioCombo->addItem( tr("Size") );
	
	for ( int i = 0; i < nfpspresets; ++i )
		framerateCombo->addItem( QString::number( fpsPresets[i], 'f', 2 ) );
	
	scanningCombo->addItem( tr("Progressive") );
	scanningCombo->addItem( tr("Top Field First") );
	scanningCombo->addItem( tr("Bottom Field First") );
	
	widthSpinBox->setValue( p.getVideoWidth() );
	heightSpinBox->setValue( p.getVideoHeight() );

	double ar = p.getVideoWidth() * p.getVideoSAR() / p.getVideoHeight();
	if ( qAbs( ar - 16./9. ) < 1e-3 )
		ratioCombo->setCurrentIndex( 0 );
	else if ( qAbs( ar - 4./3. ) < 1e-3 )
		ratioCombo->setCurrentIndex( 1 );
	else
		ratioCombo->setCurrentIndex( 2 );
	
	// what the project has is kept when OK is clicked: a cadence or a pixel shape which no preset has is not replaced in silence
	originalWidth = p.getVideoWidth();
	originalHeight = p.getVideoHeight();
	originalSar = p.getVideoSAR();
	customFps = p.getVideoFrameRate() * (p.getVideoInterlaced() ? 2 : 1);
	bool found = false;
	for ( int i = 0; i < nfpspresets; ++i ) {
		if ( qAbs( customFps - fpsPresets[i] ) < 1e-3 ) {
			framerateCombo->setCurrentIndex( i );
			found = true;
			break;
		}
	}
	if ( !found && customFps >= 1 ) {
		framerateCombo->addItem( QString::number( customFps, 'f', 2 ) );
		framerateCombo->setCurrentIndex( nfpspresets );
	}
	
	scanningCombo->setEnabled( false );
	
	connect( videoPresetCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(presetChanged(int)) );
}



void ProjectProfileDialog::presetChanged( int index )
{
	if ( index == 0 )
		return;
	
	widthSpinBox->setValue( vPresets[index - 1].width );
	heightSpinBox->setValue( vPresets[index - 1].height );
	
	if ( vPresets[index - 1].ratio == "16:9" )
		ratioCombo->setCurrentIndex( 0 );
	else if ( vPresets[index - 1].ratio == "4:3" )
		ratioCombo->setCurrentIndex( 1 );
	
	framerateCombo->setCurrentIndex( vPresets[index - 1].framerate );
}



void ProjectProfileDialog::done( int r )
{
	/*if ( r == QDialog::Accepted ) {
		if ( widthSpinBox->value() % 2 || heightSpinBox->value() % 2 ) {
			QMessageBox::warning( this, tr("Error"), tr("Width and Height must be multiple of 2.") );
			return;
		}
	}*/

	QDialog::done( r );
}



Profile ProjectProfileDialog::getCurrentProfile()
{
	Profile p;
	int w = widthSpinBox->value();
	if ( w % 2 )
		--w;
	if ( w < 64 )
		w = 64;
	
	int h = heightSpinBox->value();
	if ( h % 2 )
		--h;
	if ( h < 64 )
		h = 64;
		
	p.setVideoWidth( w );
	p.setVideoHeight( h );
	
	double r = (double)w / (double)h;
	if ( ratioCombo->currentText() == "16:9" )
		r = 16. / 9.;
	else if ( ratioCombo->currentText() == "4:3" )
		r = 4. / 3.;
	
	double sar = (double)h * r / (double)w;
	// the size and the shape of the pixels of the project, untouched: the pixels stay what they were (a ratio which is not a
	// usual one is "Size", which would make them square)
	if ( ratioCombo->currentIndex() == ratioCombo->count() - 1 && w == originalWidth - originalWidth % 2 && h == originalHeight - originalHeight % 2
		&& originalSar >= MINPROJECTSAR && originalSar < MAXPROJECTSAR )
		sar = originalSar;
	// A project with a pixel shape which the loading does not take could not be opened again (a portrait size with the ratio
	// of a landscape one): the pixels are square, and what is shown says so.
	if ( sar < MINPROJECTSAR || sar >= MAXPROJECTSAR ) {
		sar = 1.0;
		ratioCombo->setCurrentIndex( ratioCombo->count() - 1 );
	}
	p.setVideoSAR( sar );
	
	int fpsIndex = framerateCombo->currentIndex();
	p.setVideoFrameRate( fpsIndex >= nfpspresets ? customFps : fpsPresets[ qMax( fpsIndex, 0 ) ] );
	p.setVideoFrameDuration( MICROSECOND / p.getVideoFrameRate() );
	
	return p;
}
