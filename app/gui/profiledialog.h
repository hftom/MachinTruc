#ifndef PROFILEDIALOG_H
#define PROFILEDIALOG_H

#include <QPushButton>
#include <QTime>

#include "engine/source.h"
#include "ui_profile.h"



// The properties of a source. Those of the picture of a video file can be
// corrected when the file says them wrong.
class ProfileDialog : public QDialog, protected Ui::ProfileDlg
{
	Q_OBJECT
public:
	ProfileDialog( QWidget *parent, Source *src ) : QDialog( parent ), source( src ) {
		setupUi( this );
		const Profile &p = source->getProfile();
		const Profile &file = source->getDetectedProfile();
		nameLab->setText( source->getFileName() );
		int hours, mins, secs/*, us*/;
		secs = p.getStreamDuration() / MICROSECOND;
		mins = secs / 60;
		secs %= 60;
		hours = mins / 60;
		mins %= 60;
		timeLab->setText( QTime( hours, mins, secs ).toString("hh:mm:ss") );
		editable = source->getType() == InputBase::FFMPEG && p.hasVideo();
		if ( p.hasVideo() ) {
			sizeLab->setText( QString("%1 x %2").arg( p.getVideoWidth() ).arg( p.getVideoHeight() ) );
			videoCodec->setText( p.getVideoCodecName() );
			fpsLab->setText( QString::number( p.getVideoFrameRate(), 'f', 2 ) );

			addChoice( interlaceCombo, tr("No"), 0, interlaceChoice( file ) );
			addChoice( interlaceCombo, tr("TFF"), 1, interlaceChoice( file ) );
			addChoice( interlaceCombo, tr("BFF"), 2, interlaceChoice( file ) );
			Profile names;
			// what the file says is always one of the choices: without it the first one would be shown as chosen
			QList<int> spcs = QList<int>() << Profile::SPC_709 << Profile::SPC_601_625 << Profile::SPC_601_525;
			if ( !spcs.contains( file.getVideoColorSpace() ) )
				spcs.prepend( file.getVideoColorSpace() );
			foreach ( int v, spcs ) {
				names.setVideoColorSpace( v );
				addChoice( spcCombo, names.colorSpaceName(), v, file.getVideoColorSpace() );
			}
			QList<int> pris = QList<int>() << Profile::PRI_709 << Profile::PRI_601_625 << Profile::PRI_601_525;
			if ( !pris.contains( file.getVideoColorPrimaries() ) )
				pris.prepend( file.getVideoColorPrimaries() );
			foreach ( int v, pris ) {
				names.setVideoColorPrimaries( v );
				addChoice( primCombo, names.colorPrimariesName(), v, file.getVideoColorPrimaries() );
			}
			QList<int> gammas = QList<int>() << Profile::GAMMA_709 << Profile::GAMMA_601 << Profile::GAMMA_SRGB;
			if ( !gammas.contains( file.getVideoGammaCurve() ) )
				gammas.prepend( file.getVideoGammaCurve() );
			foreach ( int v, gammas ) {
				names.setVideoGammaCurve( v );
				addChoice( gammaCombo, names.gammaCurveName(), v, file.getVideoGammaCurve() );
			}
			sarSpin->setRange( 0.1, 10 );
			sarSpin->setToolTip( tr("File: %1").arg( file.getVideoSAR() ) );
			fill( p );
		}
		if ( p.hasAudio() ) {
			audioCodec->setText( p.getAudioCodecName() );
			sampleRate->setText( QString::number( p.getAudioSampleRate() ) );
			channels->setText( QString::number( p.getAudioChannels() ) );
			layoutName->setText( p.getAudioLayoutName() );
		}
		interlaceCombo->setEnabled( editable );
		spcCombo->setEnabled( editable );
		primCombo->setEnabled( editable );
		gammaCombo->setEnabled( editable );
		sarSpin->setEnabled( editable );
		fullRangeBox->setEnabled( editable );
		if ( editable )
			connect( buttonBox->addButton( QDialogButtonBox::Reset ), &QPushButton::clicked,
				[this](){ fill( source->getDetectedProfile() ); } );
	}

	// what differs from the file, as a mask of Profile::Forced with the values
	int overrides( Profile &values ) {
		if ( !editable )
			return 0;
		const Profile &file = source->getDetectedProfile();
		int forced = 0;
		values = file;
		if ( qAbs( sarSpin->value() - file.getVideoSAR() ) > 1e-5 ) {
			forced |= Profile::FORCE_SAR;
			values.setVideoSAR( sarSpin->value() );
		}
		int il = interlaceCombo->currentData().toInt();
		if ( il != interlaceChoice( file ) ) {
			forced |= Profile::FORCE_INTERLACE;
			values.setVideoInterlaced( il > 0 );
			values.setVideoTopFieldFirst( il != 2 );
		}
		if ( spcCombo->currentData().toInt() != file.getVideoColorSpace() ) {
			forced |= Profile::FORCE_COLORSPACE;
			values.setVideoColorSpace( spcCombo->currentData().toInt() );
		}
		if ( primCombo->currentData().toInt() != file.getVideoColorPrimaries() ) {
			forced |= Profile::FORCE_PRIMARIES;
			values.setVideoColorPrimaries( primCombo->currentData().toInt() );
		}
		if ( gammaCombo->currentData().toInt() != file.getVideoGammaCurve() ) {
			forced |= Profile::FORCE_GAMMA;
			values.setVideoGammaCurve( gammaCombo->currentData().toInt() );
		}
		if ( fullRangeBox->isChecked() != file.getVideoColorFullRange() ) {
			forced |= Profile::FORCE_RANGE;
			values.setVideoColorFullRange( fullRangeBox->isChecked() );
		}
		return forced;
	}

private:
	static int interlaceChoice( const Profile &p ) {
		if ( !p.getVideoInterlaced() )
			return 0;
		return p.getVideoTopFieldFirst() ? 1 : 2;
	}

	// the one of the file is told
	void addChoice( QComboBox *combo, const QString &name, int value, int file ) {
		combo->addItem( value == file ? tr("%1 (file)").arg( name ) : name, value );
	}

	void fill( const Profile &p ) {
		interlaceCombo->setCurrentIndex( qMax( interlaceCombo->findData( interlaceChoice( p ) ), 0 ) );
		spcCombo->setCurrentIndex( qMax( spcCombo->findData( p.getVideoColorSpace() ), 0 ) );
		primCombo->setCurrentIndex( qMax( primCombo->findData( p.getVideoColorPrimaries() ), 0 ) );
		gammaCombo->setCurrentIndex( qMax( gammaCombo->findData( p.getVideoGammaCurve() ), 0 ) );
		sarSpin->setValue( p.getVideoSAR() );
		fullRangeBox->setChecked( p.getVideoColorFullRange() );
	}

	Source *source;
	bool editable;
};
#endif // PROFILEDIALOG_H
