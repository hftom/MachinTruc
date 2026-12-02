#include "engine/audioanalysis.h"

#include "analysisstatus.h"



AnalysisStatus::AnalysisStatus( QWidget *parent, Parameter *p, Clip *c ) : ParameterWidget( parent, p ),
	start( 0 ),
	duration( 0 )
{
	if ( c ) {
		path = c->sourcePath();
		start = c->start();
		duration = c->length() * qAbs( c->getSpeed() );
	}

	box = new QBoxLayout( QBoxLayout::LeftToRight );
	box->setContentsMargins( 0, 0, 0, 0 );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	box->addWidget( label );
	text = new QLabel();
	text->setWordWrap( true );
	widgets.append( text );
	box->addWidget( text, 1 );

	connect( &timer, SIGNAL(timeout()), this, SLOT(refresh()) );
	if ( c ) {
		timer.start( 300 );
		refresh();
	}
}



void AnalysisStatus::refresh()
{
	QSharedPointer<const AnalysisData> data = AudioAnalysisCache::instance()->get( path );
	if ( !data ) {
		text->setText( tr("Analyzing...") );
		return;
	}

	timer.stop();
	double loudness, peak;
	if ( data->measure( start, duration, loudness, peak ) )
		text->setText( tr("Measured: %1 LUFS, peak %2 dB").arg( loudness, 0, 'f', 1 ).arg( peak, 0, 'f', 1 ) );
	else
		text->setText( tr("No sound in this part of the file.") );
}
