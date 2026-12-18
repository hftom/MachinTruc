#include <QGraphicsView>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>

#include "timeline.h"
#include "gui/hintbar.h"
#include "timelineoverview.h"

// narrower, the frame could not be grabbed
#define MINFRAMEWIDTH 12.0
// pixels around a side of the frame where it is grabbed
#define SIDEOUT 4.0
#define SIDEIN 2.0



TimelineOverview::TimelineOverview( Timeline *t, QGraphicsView *v, QWidget *parent )
	: QWidget( parent ),
	timeline( t ),
	view( v ),
	dragged( NOTHING ),
	pressX( 0 ),
	pressStart( 0 ),
	pressSpan( 0 ),
	fixedTime( 0 ),
	sideOffset( 0 )
{
	setFixedHeight( OVERVIEWHEIGHT );
	setMouseTracking( true );
}



double TimelineOverview::span() const
{
	return qMax( timeline->sceneRect().width() * timeline->shownZoom(), 1.0 );
}



double TimelineOverview::shownStart() const
{
	return view->horizontalScrollBar()->value() * timeline->shownZoom();
}



double TimelineOverview::shownDuration() const
{
	return view->viewport()->width() * timeline->shownZoom();
}



QRectF TimelineOverview::frameRect() const
{
	double total = span();
	double left = shownStart() / total * width();
	double w = shownDuration() / total * width();
	if ( w < MINFRAMEWIDTH ) {
		left -= (MINFRAMEWIDTH - w) / 2;
		w = MINFRAMEWIDTH;
	}
	w = qMin( w, (double)width() );
	return QRectF( qBound( 0.0, left, width() - w ), 0, w, height() );
}



void TimelineOverview::paintEvent( QPaintEvent *event )
{
	Q_UNUSED( event );
	QPainter painter( this );
	painter.fillRect( rect(), QColor( "#1c1c1c" ) );
	Scene *scene = timeline->getScene();
	if ( !scene )
		return;

	double total = span();
	auto x = [&]( double time ) { return time / total * width(); };

	double zoneStart, zoneEnd;
	bool zone = timeline->getZone( zoneStart, zoneEnd );
	QRectF zoneRect;
	if ( zone ) {
		zoneRect = QRectF( x( zoneStart ), 0, qMax( x( zoneEnd ) - x( zoneStart ), 2.0 ), height() );
		painter.fillRect( zoneRect, QColor( 40, 130, 255, 90 ) );
	}

	// a line for each track, the first one at the bottom
	int count = scene->tracks.count();
	double row = qMin( 12.0, (height() - 6.0) / qMax( count, 1 ) );
	double block = qMax( 1.0, row > 4 ? row - 2 : row );
	double bottom = height() - 4;
	for ( int i = 0; i < count; ++i ) {
		Track *track = scene->tracks.at( i );
		double top = bottom - (i + 1) * row + (row - block);
		for ( int j = 0; j < track->clipCount(); ++j ) {
			Clip *c = track->clipAt( j );
			painter.fillRect( QRectF( x( c->position() ), top, qMax( 1.0, x( c->length() ) - 1 ), block ), QColor( "#6f95c4" ) );
		}
	}
	if ( zone )
		painter.fillRect( QRectF( zoneRect.left(), height() - 3, zoneRect.width(), 3 ), QColor( 40, 130, 255 ) );

	QRectF frame = frameRect();
	painter.fillRect( frame, QColor( 255, 255, 255, 45 ) );
	QColor border( "#ffffff" );
	painter.fillRect( QRectF( frame.left(), 0, 2, height() ), border );
	painter.fillRect( QRectF( frame.right() - 2, 0, 2, height() ), border );
	painter.fillRect( QRectF( frame.left(), 0, frame.width(), 1 ), border );
	painter.fillRect( QRectF( frame.left(), height() - 1, frame.width(), 1 ), border );

	painter.fillRect( QRectF( x( timeline->playheadTime() ) - 1, 0, 2, height() ), QColor( 255, 45, 45 ) );
}



TimelineOverview::Part TimelineOverview::partAt( double x ) const
{
	QRectF frame = frameRect();
	if ( x >= frame.left() - SIDEOUT && x <= frame.left() + SIDEIN )
		return LEFTSIDE;
	if ( x >= frame.right() - SIDEIN && x <= frame.right() + SIDEOUT )
		return RIGHTSIDE;
	if ( x > frame.left() && x < frame.right() )
		return INSIDE;
	return NOTHING;
}



void TimelineOverview::showFrom( double time )
{
	view->horizontalScrollBar()->setValue( qRound( time / timeline->shownZoom() ) );
	update();
}



void TimelineOverview::mousePressEvent( QMouseEvent *event )
{
	if ( event->button() != Qt::LeftButton || !timeline->getScene() )
		return;

	double x = event->localPos().x();
	pressSpan = span();
	dragged = partAt( x );
	// the view must not go back to the playhead while it is moved
	timeline->holdView( true );

	if ( dragged == NOTHING ) {
		// show what is clicked, which can then be dragged
		showFrom( x / width() * pressSpan - shownDuration() / 2 );
		dragged = INSIDE;
	}
	pressX = x;
	pressStart = shownStart();
	if ( dragged == LEFTSIDE ) {
		fixedTime = pressStart + shownDuration();
		sideOffset = x - frameRect().left();
	}
	else if ( dragged == RIGHTSIDE ) {
		fixedTime = pressStart;
		sideOffset = x - frameRect().right();
	}
}



void TimelineOverview::mouseMoveEvent( QMouseEvent *event )
{
	double x = event->localPos().x();
	if ( dragged == NOTHING ) {
		switch ( partAt( x ) ) {
			case LEFTSIDE:
			case RIGHTSIDE: setCursor( Qt::SizeHorCursor ); break;
			case INSIDE: setCursor( Qt::OpenHandCursor ); break;
			default: setCursor( Qt::PointingHandCursor );
		}
		return;
	}

	if ( dragged == INSIDE ) {
		showFrom( pressStart + (x - pressX) / width() * pressSpan );
		return;
	}

	// a side: the scale is the one closest to the duration framed
	double side = (x - sideOffset) / width() * pressSpan;
	double duration = dragged == RIGHTSIDE ? side - fixedTime : fixedTime - side;
	timeline->setZoomShowing( duration, view->viewport()->width() );
	showFrom( dragged == RIGHTSIDE ? fixedTime : fixedTime - shownDuration() );
}



void TimelineOverview::mouseReleaseEvent( QMouseEvent *event )
{
	if ( event->button() != Qt::LeftButton )
		return;
	dragged = NOTHING;
	timeline->holdView( false );
}



void TimelineOverview::wheelEvent( QWheelEvent *event )
{
	int delta = event->angleDelta().y();
	if ( !delta )
		return;
	if ( event->modifiers() & Qt::ControlModifier ) {
		// the place pointed comes to the middle of the view
		double time = event->position().x() / width() * span();
		timeline->zoomAt( delta > 0, time, view->viewport()->width() / 2.0 );
	}
	else
		showFrom( shownStart() - (delta > 0 ? 1 : -1) * shownDuration() / 8 );
	event->accept();
}



#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void TimelineOverview::enterEvent( QEnterEvent *event )
#else
void TimelineOverview::enterEvent( QEvent *event )
#endif
{
	Q_UNUSED( event );
	timeline->hover( HintBar::OVERVIEW );
}



void TimelineOverview::leaveEvent( QEvent *event )
{
	Q_UNUSED( event );
	timeline->hover( HintBar::NONE );
}
