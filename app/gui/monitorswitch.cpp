#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "gui/monitorswitch.h"



namespace {
const int PADDING = 10;
const int HEIGHT = 25;
}



MonitorSwitch::MonitorSwitch( QWidget *parent ) : QToolButton( parent ), hovered( -1 )
{
	setCheckable( true );
	setFocusPolicy( Qt::NoFocus );
	setSizePolicy( QSizePolicy::Fixed, QSizePolicy::Fixed );
	setMouseTracking( true );
}



QSize MonitorSwitch::sizeHint() const
{
	// two segments as wide as the wider text
	int w = qMax( fontMetrics().boundingRect( sourceText() ).width(), fontMetrics().boundingRect( timelineText() ).width() );
	return QSize( 2 * (w + 2 * PADDING), HEIGHT );
}



int MonitorSwitch::segmentAt( const QPoint &pos ) const
{
	if ( !rect().contains( pos ) )
		return -1;
	return pos.x() < width() / 2 ? 0 : 1;
}



void MonitorSwitch::paintEvent( QPaintEvent * )
{
	QPainter p( this );
	p.setRenderHint( QPainter::Antialiasing );
	QRectF frame = QRectF( rect() ).adjusted( 0.5, 0.5, -0.5, -0.5 );
	double half = frame.width() / 2.0;
	QRectF segments[2] = {
		QRectF( frame.left(), frame.top(), half, frame.height() ),
		QRectF( frame.left() + half, frame.top(), half, frame.height() ) };
	QString texts[2] = { sourceText(), timelineText() };
	QColor colors[2] = { sourceColor(), timelineColor() };
	int shown = isChecked() ? 1 : 0;

	QPainterPath clip;
	clip.addRoundedRect( frame, 4, 4 );
	p.setClipPath( clip );
	for ( int i = 0; i < 2; ++i ) {
		QColor fill = palette().color( QPalette::Button );
		if ( i == shown )
			fill = colors[i];
		else if ( i == hovered && isEnabled() )
			fill = fill.lighter( 130 );
		p.fillRect( segments[i], fill );
	}
	p.setClipping( false );
	p.setPen( QPen( palette().color( QPalette::Mid ), 1 ) );
	p.setBrush( Qt::NoBrush );
	p.drawRoundedRect( frame, 4, 4 );
	p.drawLine( QPointF( frame.left() + half, frame.top() ), QPointF( frame.left() + half, frame.bottom() ) );

	QFont f = font();
	for ( int i = 0; i < 2; ++i ) {
		f.setBold( i == shown );
		p.setFont( f );
		p.setPen( i == shown ? QColor( 20, 20, 20 ) : palette().color( isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText ) );
		p.drawText( segments[i], Qt::AlignCenter, texts[i] );
	}
}



void MonitorSwitch::mousePressEvent( QMouseEvent *event )
{
	event->accept();
}



void MonitorSwitch::mouseReleaseEvent( QMouseEvent *event )
{
	int segment = segmentAt( event->pos() );
	if ( event->button() == Qt::LeftButton && segment >= 0 )
		setChecked( segment == 1 );
	event->accept();
}



void MonitorSwitch::mouseMoveEvent( QMouseEvent *event )
{
	int segment = segmentAt( event->pos() );
	if ( segment != hovered ) {
		hovered = segment;
		update();
	}
}



void MonitorSwitch::leaveEvent( QEvent * )
{
	hovered = -1;
	update();
}
