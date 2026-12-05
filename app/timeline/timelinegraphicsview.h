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
	TimelineGraphicsView( QWidget *parent ) : QGraphicsView( parent ) {
		setMouseTracking( true );
		// the tracks start after the margin: nothing of them is hidden
		setViewportMargins( TRACKMARGINWIDTH, 0, 0, 0 );
		margin = new TrackMargin( this );
	}

	TrackMargin* trackMargin() { return margin; }

public slots:
	void updateMargin() { margin->update(); }

protected:
	void resizeEvent( QResizeEvent *e ) {
		QGraphicsView::resizeEvent( e );
		QRect r = viewport()->geometry();
		margin->setGeometry( r.left() - TRACKMARGINWIDTH, r.top(), TRACKMARGINWIDTH, r.height() );
		emit sizeChanged( e->size() ); 
	}
	
	virtual void scrollContentsBy( int dx, int dy ) {
		QGraphicsView::scrollContentsBy( dx, dy );
		// the ruler stays on top: what is moved with the rest must be drawn again
		if ( dy )
			viewport()->update();
		emit scrolled( mapToScene( 0, 0 ).y() );
		margin->update();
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
	TrackMargin *margin;
};

#endif //TIMELINEGRAPHICSVIEW_H
