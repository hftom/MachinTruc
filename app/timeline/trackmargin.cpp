#include <QGraphicsView>
#include <QMouseEvent>
#include <QPainter>

#include "timeline.h"
#include "typeitem.h"
#include "gui/hintbar.h"
#include "trackmargin.h"
#include "muteicons.h"

#include <QHelpEvent>
#include <QToolTip>



TrackMargin::TrackMargin( QGraphicsView *v )
	: QWidget( v ),
	view( v )
{
	setCursor( Qt::PointingHandCursor );
	setMouseTracking( true );
}



QRectF TrackMargin::button( int track, bool video ) const
{
	Timeline *timeline = (Timeline*)view->scene();
	QRectF area = timeline->trackRect( track );
	double top = view->mapFromScene( area.topLeft() ).y();
	double h = qMin( 16.0, (area.height() - 3) / 2 );
	double x = TRACKMARKWIDTH + (TRACKMARGINWIDTH - TRACKMARKWIDTH - 16) / 2.0;
	double y = top + (area.height() - 2 * h - 1) / 2.0 + (video ? h + 1 : 0);
	return QRectF( x, y, 16, h );
}



int TrackMargin::buttonAt( const QPoint &p, bool &video ) const
{
	Timeline *timeline = (Timeline*)view->scene();
	if ( !timeline || p.y() < RULERHEIGHT )
		return -1;
	for ( int i = 0; i < timeline->trackCount(); ++i ) {
		for ( int kind = 0; kind < 2; ++kind ) {
			if ( button( i, kind == 1 ).contains( p ) ) {
				video = kind == 1;
				return i;
			}
		}
	}
	return -1;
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
		painter.fillRect( QRectF( 0, top + 1, width() - 1, h - 1 ), QColor( "#32353c" ) );
		for ( int kind = 0; kind < 2; ++kind ) {
			bool video = kind == 1, off = timeline->trackMuted( i, video );
			QRectF b = button( i, video );
			painter.fillRect( b, off ? QColor( "#3a2424" ) : QColor( "#262930" ) );
			QRectF icon = b.adjusted( 1, 1, -1, -1 );
			if ( video )
				MuteIcons::eye( &painter, icon, off ? QColor( 150, 150, 150 ) : QColor( 235, 235, 235 ) );
			else
				MuteIcons::speaker( &painter, icon, off, off ? QColor( 150, 150, 150 ) : QColor( 235, 235, 235 ) );
			if ( off )
				MuteIcons::cut( &painter, icon );
		}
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
	if ( timeline && event->button() == Qt::LeftButton ) {
		bool video = false;
		int track = buttonAt( event->pos(), video );
		if ( track >= 0 )
			timeline->muteTrack( track, video, !timeline->trackMuted( track, video ) );
		else
			timeline->chooseTrack( view->mapToScene( 0, event->pos().y() ) );
	}
}



void TrackMargin::mouseMoveEvent( QMouseEvent *event )
{
	bool video = false;
	setCursor( buttonAt( event->pos(), video ) >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor );
	QWidget::mouseMoveEvent( event );
}



bool TrackMargin::event( QEvent *e )
{
	if ( e->type() == QEvent::ToolTip && view->scene() ) {
		Timeline *timeline = (Timeline*)view->scene();
		bool video = false;
		QHelpEvent *help = (QHelpEvent*)e;
		int track = buttonAt( help->pos(), video );
		if ( track >= 0 ) {
			bool off = timeline->trackMuted( track, video );
			QString text = video ? (off ? QCoreApplication::translate( "TrackMargin", "Unmute the picture of the track" ) : QCoreApplication::translate( "TrackMargin", "Mute the picture of the track" ))
				: (off ? QCoreApplication::translate( "TrackMargin", "Unmute the sound of the track" ) : QCoreApplication::translate( "TrackMargin", "Mute the sound of the track" ));
			QToolTip::showText( help->globalPos(), text, this );
		}
		else
			QToolTip::hideText();
		return true;
	}
	return QWidget::event( e );
}



#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void TrackMargin::enterEvent( QEnterEvent *event )
#else
void TrackMargin::enterEvent( QEvent *event )
#endif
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
