#include <QColorDialog>
#include <QPainter>
#include <QPixmap>

#include "colorchooser.h"



ColorChooser::ColorChooser( bool rgba, QWidget *parent, Parameter *p, bool keyframeable ) : ParameterWidget( parent, p )
{
	Q_UNUSED( keyframeable );
	hasAlpha = rgba;
	
	QBoxLayout *b1 = new QBoxLayout( QBoxLayout::LeftToRight );
	b1->setContentsMargins( 0, 0, 0, 0 );
	widgets.append( label = new QLabel( p->name ) );
	b1->addWidget( label );
	
	QBoxLayout *b2 = new QBoxLayout( QBoxLayout::LeftToRight );
	b2->setContentsMargins( 0, 0, 0, 0 );
	widgets.append( btn = new QPushButton() );
	showColor( p->value.value<QColor>() );
	b2->addWidget( btn );
	
	box = new QBoxLayout( QBoxLayout::TopToBottom );
	box->setContentsMargins( 0, 0, 0, 0 );
	box->addLayout( b1 );
	box->addLayout( b2 );

	connect( btn, SIGNAL(clicked()), this, SLOT(showDialog()) );
}



void ColorChooser::showDialog()
{
	QColorDialog dlg;
	//dlg.setParent( this );
	if ( hasAlpha )
		dlg.setOption( QColorDialog::ShowAlphaChannel );
	dlg.setOption( QColorDialog::NoButtons );
	dlg.setCurrentColor( param->value.value<QColor>() );
	connect( &dlg, SIGNAL(currentColorChanged(const QColor&)), this, SLOT(colorChanged(const QColor&)) );
	dlg.exec();
}



void ColorChooser::showColor( const QColor &col )
{
	QPixmap pix( 32, 14 );
	pix.fill( Qt::white );
	QPainter p( &pix );
	// a checkerboard shows through translucent colors
	for ( int y = 0; y < pix.height(); y += 7 ) {
		for ( int x = (y / 7 % 2) * 7; x < pix.width(); x += 14 )
			p.fillRect( x, y, 7, 7, QColor( 150, 150, 150 ) );
	}
	QColor c = col;
	if ( !hasAlpha )
		c.setAlpha( 255 );
	p.fillRect( pix.rect(), c );
	p.end();

	btn->setIcon( QIcon( pix ) );
	btn->setIconSize( pix.size() );
	QString text = c.name();
	if ( hasAlpha && c.alpha() < 255 )
		text += QString( "  %1%" ).arg( qRound( c.alphaF() * 100 ) );
	btn->setText( text );
}



void ColorChooser::colorChanged( const QColor &col )
{
	showColor( col );
	emit valueChanged( param, col );
}



void ColorChooser::animValueChanged( double val )
{
	Q_UNUSED( val );
}
