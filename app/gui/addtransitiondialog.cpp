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
	methodCombo = new QComboBox();
	methodCombo->addItem( tr("Lengthen the clips") );
	methodCombo->addItem( tr("Overlap the clips") );
	methodCombo->setItemData( 0, tr("Uses the media which the clips have beyond the cut: the length of the timeline does not change."), Qt::ToolTipRole );
	methodCombo->setItemData( 1, tr("The clips which follow on the track move earlier: the timeline gets shorter."), Qt::ToolTipRole );
	methodCombo->setCurrentIndex( config.value( "transition/overlap", false ).toBool() ? 1 : 0 );
	form->addRow( tr("Made by:"), methodCombo );
	allTracksCheck = new QCheckBox( tr("Move the clips of all the tracks") );
	allTracksCheck->setToolTip( tr("What follows on the other tracks moves earlier too, so that they stay in step.") );
	allTracksCheck->setChecked( config.value( "transition/allTracks", false ).toBool() );
	allTracksCheck->setEnabled( methodCombo->currentIndex() == 1 );
	connect( methodCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), allTracksCheck, [this]( int i ) { allTracksCheck->setEnabled( i == 1 ); } );
	form->addRow( QString(), allTracksCheck );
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
		config.setValue( "transition/overlap", overlap() );
		config.setValue( "transition/allTracks", allTracksCheck->isChecked() );
	}
	QDialog::accept();
}
