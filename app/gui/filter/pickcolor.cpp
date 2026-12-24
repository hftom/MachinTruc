#include <QColorDialog>
#include <QLabel>
#include <QPixmap>

#include "vfx/glmask.h"
#include "videoout/videowidget.h"

#include "pickcolor.h"



PickColor::PickColor( QWidget *parent, Parameter *p, QSharedPointer<Filter> f ) : ParameterWidget( parent, p ),
	filter( f ),
	picking( false ),
	wasBypassed( false )
{
	box = new QBoxLayout( QBoxLayout::LeftToRight );
	box->setContentsMargins( 0, 0, 0, 0 );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	box->addWidget( label );

	colorBtn = new QPushButton();
	widgets.append( colorBtn );
	box->addWidget( colorBtn, 1 );

	pickBtn = new QPushButton( tr("Pick") );
	pickBtn->setCheckable( true );
	pickBtn->setToolTip( tr("Click on the video to take its color, right click to cancel") );
	widgets.append( pickBtn );
	box->addWidget( pickBtn );

	showColor( p->value.value<QColor>() );
	connect( colorBtn, SIGNAL(clicked()), this, SLOT(showDialog()) );
	connect( pickBtn, SIGNAL(toggled(bool)), this, SLOT(pickToggled(bool)) );
}



PickColor::~PickColor()
{
	if ( picking ) {
		setPicking( false );
		if ( VideoWidget::instance() )
			VideoWidget::instance()->cancelPick();
	}
}



void PickColor::showColor( const QColor &col )
{
	QPixmap pix( 32, 14 );
	pix.fill( col );
	colorBtn->setIcon( QIcon( pix ) );
	colorBtn->setIconSize( pix.size() );
	colorBtn->setText( col.name() );
}



void PickColor::showDialog()
{
	QColorDialog dlg;
	dlg.setOption( QColorDialog::NoButtons );
	dlg.setCurrentColor( param->value.value<QColor>() );
	connect( &dlg, SIGNAL(currentColorChanged(const QColor&)), this, SLOT(colorChanged(const QColor&)) );
	dlg.exec();
}



void PickColor::colorChanged( const QColor &col )
{
	showColor( col );
	emit valueChanged( param, col );
}



void PickColor::setPicking( bool on )
{
	bool was = picking;
	picking = on;
	GLMask *mask = dynamic_cast<GLMask*>( filter.data() );
	if ( mask )
		mask->setPicking( on );
	else if ( on ) {
		// the effect would change, or hide, the color to take: the video is shown without it
		wasBypassed = filter->isBypassed();
		filter->setBypassed( true );
	}
	else if ( was )
		filter->setBypassed( wasBypassed );
	VideoWidget *vw = VideoWidget::instance();
	if ( !vw )
		return;
	if ( on ) {
		connect( vw, SIGNAL(colorPicked(const QColor&)), this, SLOT(colorPicked(const QColor&)) );
		connect( vw, SIGNAL(pickCancelled()), this, SLOT(pickCancelled()) );
	}
	else
		disconnect( vw, 0, this, 0 );
}



void PickColor::pickToggled( bool on )
{
	if ( on == picking )
		return;
	setPicking( on );
	if ( VideoWidget::instance() ) {
		if ( on )
			VideoWidget::instance()->startPick();
		else
			VideoWidget::instance()->cancelPick();
	}
	emit refreshRequest();
}



void PickColor::colorPicked( const QColor &col )
{
	setPicking( false );
	pickBtn->setChecked( false );
	colorChanged( col );
	emit refreshRequest();
}



void PickColor::pickCancelled()
{
	setPicking( false );
	pickBtn->setChecked( false );
	emit refreshRequest();
}
