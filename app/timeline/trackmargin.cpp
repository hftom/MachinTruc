#include <QGraphicsView>
#include <QMouseEvent>
#include <QPainter>

#include "timeline.h"
#include "typeitem.h"
#include "gui/hintbar.h"
#include "trackmargin.h"



TrackMargin::TrackMargin( QGraphicsView *v )
	: QWidget( v ),
	view( v )
{
	setCursor( Qt::PointingHandCursor );
}



void TrackMargin::paintEvent( QPaintEvent *event )
{
	Q_UNUSED( event );
	QPainter painter( this );
	painter.fillRect( rect(), QColor( "#2b2b2b" ) );

	Timeline *timeline = (Timeline*)view->scene();
	if ( !timeline )
		return;

	// the tracks scrolled under the ruler are hidden
	painter.setClipRect( QRectF( 0, RULERHEIGHT, width(), height() ) );
	for ( int i = 0; i < timeline->trackCount(); ++i ) {
		QRectF track = timeline->trackRect( i );
		double top = view->mapFromScene( track.topLeft() ).y();
		double h = track.height();
		painter.fillRect( QRectF( 0, top + 1, width() - 1, h - 1 ), QColor( "#505050" ) );
		if ( i != timeline->activeTrack() )
			continue;

		const QColor red( 255, 45, 45 );
		painter.fillRect( QRectF( 0, top + 1, 4, h - 1 ), red );
		painter.setRenderHint( QPainter::Antialiasing );
		painter.setPen( Qt::NoPen );
		painter.setBrush( red );
		painter.drawPolygon( QPolygonF() << QPointF( 4, top + h / 2 - 6 ) << QPointF( 11, top + h / 2 )
			<< QPointF( 4, top + h / 2 + 6 ) );
		painter.setRenderHint( QPainter::Antialiasing, false );
	}
}



void TrackMargin::mousePressEvent( QMouseEvent *event )
{
	Timeline *timeline = (Timeline*)view->scene();
	if ( timeline && event->button() == Qt::LeftButton )
		timeline->chooseTrack( view->mapToScene( 0, event->pos().y() ) );
}



void TrackMargin::enterEvent( QEvent *event )
{
	Q_UNUSED( event );
	if ( view->scene() )
		((Timeline*)view->scene())->hover( HintBar::TRACKMARGIN );
}



void TrackMargin::leaveEvent( QEvent *event )
{
	Q_UNUSED( event );
	if ( view->scene() )
		((Timeline*)view->scene())->hover( HintBar::NONE );
}
