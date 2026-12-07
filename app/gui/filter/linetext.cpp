#include <QFileDialog>
#include <QFileInfo>
#include <QPushButton>

#include "vfx/subtitles.h"

#include "linetext.h"



LineText::LineText( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	box = new QBoxLayout( QBoxLayout::LeftToRight );
	box->setContentsMargins( 0, 0, 0, 0 );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	box->addWidget( label );
	QLineEdit *edit = new QLineEdit( p->value.toString() );
	widgets.append( edit );
	box->addWidget( edit, 1 );
	connect( edit, SIGNAL(textEdited(const QString&)), this, SLOT(textEdited(const QString&)) );
}



void LineText::textEdited( const QString &text )
{
	emit valueChanged( param, QVariant( text ) );
}



FontChoice::FontChoice( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	box = new QBoxLayout( QBoxLayout::LeftToRight );
	box->setContentsMargins( 0, 0, 0, 0 );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	box->addWidget( label );
	QFontComboBox *combo = new QFontComboBox();
	combo->setCurrentFont( QFont( p->value.toString() ) );
	widgets.append( combo );
	box->addWidget( combo, 1 );
	connect( combo, SIGNAL(currentFontChanged(const QFont&)), this, SLOT(fontChanged(const QFont&)) );
}



void FontChoice::fontChanged( const QFont &font )
{
	emit valueChanged( param, QVariant( font.family() ) );
}



TextBlock::TextBlock( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	box = new QBoxLayout( QBoxLayout::TopToBottom );
	box->setContentsMargins( 0, 0, 0, 0 );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	box->addWidget( label );
	edit = new QPlainTextEdit();
	edit->setPlainText( p->value.toString() );
	edit->setMinimumHeight( 220 );
	edit->setLineWrapMode( QPlainTextEdit::NoWrap );
	if ( !p->help.isEmpty() ) {
		label->setToolTip( p->help );
		edit->setToolTip( p->help );
	}
	widgets.append( edit );
	box->addWidget( edit );
	connect( edit, SIGNAL(textChanged()), this, SLOT(textChanged()) );
}



void TextBlock::textChanged()
{
	emit valueChanged( param, QVariant( edit->toPlainText() ) );
}



SrtFile::SrtFile( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	box = new QBoxLayout( QBoxLayout::TopToBottom );
	box->setContentsMargins( 0, 0, 0, 0 );
	QBoxLayout *row = new QBoxLayout( QBoxLayout::LeftToRight );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	row->addWidget( label );
	QPushButton *button = new QPushButton( tr("Open...") );
	widgets.append( button );
	row->addWidget( button, 1 );
	box->addLayout( row );
	status = new QLabel();
	status->setWordWrap( true );
	widgets.append( status );
	box->addWidget( status );
	showValue( p->value.toString() );
	connect( button, SIGNAL(clicked()), this, SLOT(browse()) );
}



void SrtFile::showValue( const QString &path )
{
	if ( path.isEmpty() ) {
		status->setText( tr("No file chosen.") );
		return;
	}
	QSharedPointer<const Subtitles> s = Subtitles::load( path );
	if ( !s )
		status->setText( tr("%1: missing, or not a subtitles file.").arg( QFileInfo( path ).fileName() ) );
	else {
		int seconds = (int)s->entries.last().end;
		status->setText( tr("%1: %2 subtitles, up to %3").arg( QFileInfo( path ).fileName() ).arg( s->entries.count() )
			.arg( QString( "%1:%2:%3" ).arg( seconds / 3600 ).arg( (seconds / 60) % 60, 2, 10, QChar('0') ).arg( seconds % 60, 2, 10, QChar('0') ) ) );
	}
}



void SrtFile::browse()
{
	QString dir = QFileInfo( param->value.toString() ).absolutePath();
	QString path = QFileDialog::getOpenFileName( this, tr("Open a subtitles file"), param->value.toString().isEmpty() ? QString() : dir,
		tr("Subtitles (*.srt *.SRT)") );
	if ( path.isEmpty() )
		return;
	showValue( path );
	emit valueChanged( param, QVariant( path ) );
}
