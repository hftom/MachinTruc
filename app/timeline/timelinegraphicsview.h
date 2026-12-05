#ifndef TIMELINEGRAPHICSVIEW_H
#define TIMELINEGRAPHICSVIEW_H

#include <QGraphicsView>
#include <QResizeEvent>
#include <QDebug>



class TimelineGraphicsView : public QGraphicsView
{
	Q_OBJECT
public:
	TimelineGraphicsView( QWidget *parent ) : QGraphicsView( parent ) {
		setMouseTracking( true );
	}

protected:
	void resizeEvent( QResizeEvent *e ) {
		QGraphicsView::resizeEvent( e );
		emit sizeChanged( e->size() ); 
	}
	
	virtual void scrollContentsBy( int dx, int dy ) {
		QGraphicsView::scrollContentsBy( dx, dy );
		emit scrolled( mapToScene( 0, 0 ).y() );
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
};

#endif //TIMELINEGRAPHICSVIEW_H
