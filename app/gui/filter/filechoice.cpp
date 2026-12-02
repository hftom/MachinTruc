#include <QFileDialog>
#include <QFileInfo>
#include <QToolButton>

#include "vfx/cubelut.h"

#include "filechoice.h"



FileChoice::FileChoice( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	box = new QBoxLayout( QBoxLayout::TopToBottom );
	box->setContentsMargins( 0, 0, 0, 0 );

	QBoxLayout *row = new QBoxLayout( QBoxLayout::LeftToRight );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	row->addWidget( label );

	combo = new QComboBox();
	widgets.append( combo );
	QStringList ids = p->min.toStringList();
	QStringList labels = p->max.toStringList();
	nbuiltins = qMin( ids.count(), labels.count() );
	for ( int i = 0; i < nbuiltins; ++i )
		combo->addItem( labels[i], ids[i] );
	combo->addItem( tr("Custom file...") );
	row->addWidget( combo, 1 );

	QToolButton *browseBtn = new QToolButton();
	browseBtn->setText( "..." );
	browseBtn->setToolTip( tr("Open a .cube file") );
	widgets.append( browseBtn );
	row->addWidget( browseBtn );
	box->addLayout( row );

	error = new QLabel( tr("This file is missing or is not a 3D .cube table.") );
	error->setWordWrap( true );
	error->setStyleSheet( "QLabel { color: #ff6060; }" );
	box->addWidget( error );

	showValue( p->value.toString() );

	// activated is only emitted on user interaction
	connect( combo, SIGNAL(activated(int)), this, SLOT(activated(int)) );
	connect( browseBtn, SIGNAL(clicked()), this, SLOT(browse()) );
}



void FileChoice::showValue( const QString &value )
{
	current = value;
	int index = combo->findData( value );
	if ( index < 0 ) {
		index = nbuiltins;
		combo->setItemText( index, QFileInfo( value ).fileName() );
		combo->setItemData( index, value, Qt::ToolTipRole );
	}
	else {
		combo->setItemText( nbuiltins, tr("Custom file...") );
		combo->setItemData( nbuiltins, QVariant(), Qt::ToolTipRole );
	}
	combo->setCurrentIndex( index );
	error->setVisible( CubeLut::load( value ).isNull() );
}



void FileChoice::activated( int index )
{
	if ( index >= nbuiltins ) {
		browse();
		return;
	}

	QString value = combo->itemData( index ).toString();
	if ( value != current ) {
		showValue( value );
		emit valueChanged( param, QVariant( value ) );
	}
}



void FileChoice::browse()
{
	QString dir = current.startsWith( "builtin:" ) ? QString() : QFileInfo( current ).absolutePath();
	QString path = QFileDialog::getOpenFileName( this, tr("Open a .cube file"), dir, tr("3D LUT (*.cube *.CUBE)") );
	if ( path.isEmpty() || path == current ) {
		// restore the combo
		showValue( current );
		return;
	}

	showValue( path );
	emit valueChanged( param, QVariant( path ) );
}
