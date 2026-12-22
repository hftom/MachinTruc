#ifndef TIMELINEGRAPHICSVIEW_H
#define TIMELINEGRAPHICSVIEW_H

#include <QGraphicsView>
#include <QResizeEvent>
#include <QDebug>

#include "trackmargin.h"



class TimelineGraphicsView : public QGraphicsView
{
	Q_OBJECT
public:
	TimelineGraphicsView( QWidget *parent ) : QGraphicsView( parent ), margin( NULL ) {
		setMouseTracking( true );
	}

	// Only for the view of a timeline: the margin takes a timeline for the scene,
	// and the animation editor uses this class too.
	void addTrackMargin() {
		if ( margin )
			return;
		// the tracks start after the margin: nothing of them is hidden
		setViewportMargins( TRACKMARGINWIDTH, 0, 0, 0 );
		margin = new TrackMargin( this );
		placeMargin();
	}

	TrackMargin* trackMargin() { return margin; }

public slots:
	void updateMargin() { if ( margin ) margin->update(); }

protected:
	void resizeEvent( QResizeEvent *e ) {
		QGraphicsView::resizeEvent( e );
		placeMargin();
		emit sizeChanged( e->size() ); 
	}
	
	virtual void scrollContentsBy( int dx, int dy ) {
		QGraphicsView::scrollContentsBy( dx, dy );
		// the ruler stays on top: what is moved with the rest must be drawn again. And the playhead,
		// moved by the same event which scrolls the view to follow it: the view moves the picture of
		// where it was (and its tint) along, which then stays
		if ( dx || dy )
			viewport()->update();
		emit scrolled( mapToScene( 0, 0 ).y() );
		updateMargin();
	}

	virtual void mouseMoveEvent( QMouseEvent *event ) {
		emit viewMouseMove( mapToScene( event->pos() ) );
		QGraphicsView::mouseMoveEvent( event );
	}
	
	virtual void leaveEvent( QEvent *event ) {
		emit viewMouseLeave();
		QGraphicsView::leaveEvent( event );
	}
	
signals:
	void sizeChanged( const QSize& );
	void viewMouseMove( QPointF pos );
	void viewMouseLeave();
	void scrolled( qreal top );

private:
	void placeMargin() {
		if ( !margin )
			return;
		QRect r = viewport()->geometry();
		margin->setGeometry( r.left() - TRACKMARGINWIDTH, r.top(), TRACKMARGINWIDTH, r.height() );
	}

	TrackMargin *margin;
};

#endif //TIMELINEGRAPHICSVIEW_H
