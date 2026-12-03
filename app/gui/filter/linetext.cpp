#include <QLabel>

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
