#include <QLabel>

#include "choice.h"



// the labels are in the max value of the parameter
Choice::Choice( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	box = new QBoxLayout( QBoxLayout::LeftToRight );
	box->setContentsMargins( 0, 0, 0, 0 );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	box->addWidget( label );
	combo = new QComboBox();
	widgets.append( combo );
	combo->addItems( p->max.toStringList() );
	combo->setCurrentIndex( p->value.toInt() );
	box->addWidget( combo, 1 );

	// activated is only emitted on user interaction
	connect( combo, SIGNAL(activated(int)), this, SLOT(activated(int)) );
}



void Choice::activated( int index )
{
	if ( index != param->value.toInt() )
		emit valueChanged( param, QVariant( index ) );
}
