#include <QDebug>
#include <QGraphicsView>
#include <QScrollBar>

#include "animscene.h"

#define DEFAULTZOOM 102400.0
#define ZOOMMAX 3276800.0
#define ZOOMMIN 800.0



AnimScene::AnimScene( AnimItem *a ) : QGraphicsScene(),
	anim( a )
{
	//zoom = DEFAULTZOOM;
	//viewWidth = 0;
	
	setBackgroundBrush( QBrush( QColor(255,255,255) ) );
	addItem( anim );
}



void AnimScene::viewSizeChanged( const QSize &size )
{
	anim->setSize( size ); // emits viewChanged, which sets the scene rect
	setSceneRect( 0, 0, anim->rect().width(), size.height() );
}



// The item is zoomed: the scene is as wide as it and the view shows the part at scroll.
void AnimScene::viewChanged( double width, double scroll )
{
	setSceneRect( 0, 0, width, sceneRect().height() );
	foreach ( QGraphicsView *view, views() )
		view->horizontalScrollBar()->setValue( qRound( scroll ) );

	// what the view really scrolled to (its range can be smaller)
	if ( !views().isEmpty() )
		anim->setScrollX( views().first()->horizontalScrollBar()->value() );
}
