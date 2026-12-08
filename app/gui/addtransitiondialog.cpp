#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "engine/filtercollection.h"

#include "addtransitiondialog.h"
#include "appconfig.h"



double AddTransitionDialog::defaultSeconds()
{
	AppConfig config;
	return qBound( 0.1, config.value( "transition/seconds", 1.0 ).toDouble(), 30.0 );
}



AddTransitionDialog::AddTransitionDialog( QWidget *parent, int cuts ) : QDialog( parent )
{
	setWindowTitle( tr("Add a transition") );
	AppConfig config;
	FilterCollection *fc = FilterCollection::getGlobalInstance();

	QVBoxLayout *box = new QVBoxLayout( this );
	box->addWidget( new QLabel( cuts > 1 ? tr("Between each of the %1 pairs of clips which follow each other.").arg( cuts ) : tr("Between the two clips, centered on the cut.") ) );

	QFormLayout *form = new QFormLayout();
	videoCombo = new QComboBox();
	for ( int i = 0; i < fc->videoTransitions.count(); ++i )
		videoCombo->addItem( fc->videoTransitions[i].name );
	audioCombo = new QComboBox();
	for ( int i = 0; i < fc->audioTransitions.count(); ++i )
		audioCombo->addItem( fc->audioTransitions[i].name );
	// by the identifier, which does not change with the language
	QString video = config.value( "transition/video" ).toString(), audio = config.value( "transition/audio" ).toString();
	for ( int i = 0; i < fc->videoTransitions.count(); ++i ) {
		if ( fc->videoTransitions[i].identifier == video )
			videoCombo->setCurrentIndex( i );
	}
	for ( int i = 0; i < fc->audioTransitions.count(); ++i ) {
		if ( fc->audioTransitions[i].identifier == audio )
			audioCombo->setCurrentIndex( i );
	}
	lengthSpin = new QDoubleSpinBox();
	lengthSpin->setRange( 0.1, 30.0 );
	lengthSpin->setDecimals( 2 );
	lengthSpin->setSingleStep( 0.1 );
	lengthSpin->setSuffix( " s" );
	lengthSpin->setValue( defaultSeconds() );
	form->addRow( tr("Picture:"), videoCombo );
	form->addRow( tr("Sound:"), audioCombo );
	form->addRow( tr("Length:"), lengthSpin );
	box->addLayout( form );

	remember = new QCheckBox( tr("Keep these choices for the next ones") );
	remember->setChecked( true );
	box->addWidget( remember );
	QDialogButtonBox *buttons = new QDialogButtonBox( QDialogButtonBox::Ok | QDialogButtonBox::Cancel );
	connect( buttons, SIGNAL(accepted()), this, SLOT(accept()) );
	connect( buttons, SIGNAL(rejected()), this, SLOT(reject()) );
	box->addWidget( buttons );
}



void AddTransitionDialog::setCurrent( const QString &video, const QString &audio, double seconds )
{
	int i = videoCombo->findText( video );
	if ( i >= 0 )
		videoCombo->setCurrentIndex( i );
	i = audioCombo->findText( audio );
	if ( i >= 0 )
		audioCombo->setCurrentIndex( i );
	if ( seconds > 0 )
		lengthSpin->setValue( seconds );
	setWindowTitle( tr("Change the transition") );
}



void AddTransitionDialog::accept()
{
	if ( remember->isChecked() ) {
		FilterCollection *fc = FilterCollection::getGlobalInstance();
		AppConfig config;
		if ( videoCombo->currentIndex() >= 0 && videoCombo->currentIndex() < fc->videoTransitions.count() )
			config.setValue( "transition/video", fc->videoTransitions.at( videoCombo->currentIndex() ).identifier );
		if ( audioCombo->currentIndex() >= 0 && audioCombo->currentIndex() < fc->audioTransitions.count() )
			config.setValue( "transition/audio", fc->audioTransitions.at( audioCombo->currentIndex() ).identifier );
		config.setValue( "transition/seconds", lengthSpin->value() );
	}
	QDialog::accept();
}
