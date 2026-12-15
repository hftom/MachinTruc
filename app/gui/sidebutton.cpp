#include <QPainter>
#include <QStyleOptionToolButton>
#include <QStylePainter>

#include "gui/sidebutton.h"



namespace {
const int MARGIN = 6;
const int SPACING = 4;
}



SideButton::SideButton( QWidget *parent ) : QToolButton( parent )
{
	setToolButtonStyle( Qt::ToolButtonTextUnderIcon );
	setSizePolicy( QSizePolicy::Fixed, QSizePolicy::Fixed );
}



QSize SideButton::sizeHint() const
{
	// as wide as a tab is tall, as tall as the text and the icon
	int height = MARGIN + fontMetrics().boundingRect( text() ).width() + SPACING + iconSize().height() + MARGIN;
	return QSize( iconSize().width() + 2 * MARGIN, height );
}



void SideButton::paintEvent( QPaintEvent * )
{
	QStylePainter p( this );
	QStyleOptionToolButton option;
	initStyleOption( &option );
	// the frame: sunken while checked or pressed, as for any tool button
	p.drawPrimitive( QStyle::PE_PanelButtonTool, option );

	QPoint shift = isDown() ? QPoint( 1, 1 ) : QPoint( 0, 0 );
	QFontMetrics fm = fontMetrics();
	int textWidth = fm.boundingRect( text() ).width();

	// the icon at the bottom, the text starts just above it and goes up
	int iconTop = height() - MARGIN - iconSize().height();
	p.save();
	p.translate( QPointF( width() / 2.0, iconTop - SPACING ) + shift );
	p.rotate( -90 );
	p.setPen( palette().color( isEnabled() ? QPalette::Normal : QPalette::Disabled, QPalette::ButtonText ) );
	p.drawText( QRect( 0, -fm.height() / 2 - 1, textWidth + 2, fm.height() + 2 ), Qt::AlignLeft | Qt::AlignVCenter, text() );
	p.restore();

	QIcon::Mode mode = !isEnabled() ? QIcon::Disabled : (option.state & QStyle::State_MouseOver ? QIcon::Active : QIcon::Normal);
	QPixmap pixmap = icon().pixmap( windowHandle(), iconSize(), mode, isChecked() ? QIcon::On : QIcon::Off );
	QSizeF logical = pixmap.size() / pixmap.devicePixelRatio();
	p.drawPixmap( QPointF( (width() - logical.width()) / 2.0, iconTop ) + shift, pixmap );
}
