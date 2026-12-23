#include <QTimer>
#include <QMenu>

#include "engine/filtercollection.h"
#include "gui/mimetypes.h"
#include "grapheffectitem.h"

#define ITEMSPACING 15.0



Graph::Graph( bool audio )
	: isAudio( audio ),
	keys( false ),
	viewHeight( 0 ),
	currentClip( NULL ),
	currentThumb( NULL ),
	selectedItem( NULL )
{
	setBackgroundBrush( QBrush( QColor( "#2a2a2a" ) ) );
}



double Graph::topFor( int rank, const QList<double> &heights )
{
	// under the picture of the clip, then under each other; a rank which has no height yet is one with a name of one line
	double y = ITEMSPACING * 3 / 2 + ICONSIZEHEIGHT;
	for ( int i = 0; i < rank; ++i )
		y += ( i < heights.count() ? heights.at( i ) : GraphEffectItem::heightFor( "M" ) ) + ITEMSPACING;
	return y;
}



QList<double> Graph::heightsOf( const QList<GraphEffectItem*> &items )
{
	QList<double> list;
	for ( GraphEffectItem *g : items )
		list << g->rect().height();
	return list;
}



// the arrows of the chain, from the clip down to its last effect
void Graph::drawBackground( QPainter *painter, const QRectF &rect )
{
	QGraphicsScene::drawBackground( painter, rect );
	if ( !currentClip )
		return;

	int count = isAudio ? currentClip->getClip()->audioFilters.count() : currentClip->getClip()->videoFilters.count();
	painter->save();
	painter->setRenderHint( QPainter::Antialiasing );
	const QColor color( "#8a8a8a" );
	double x = ICONSIZEWIDTH / 2;
	for ( int i = 0; i < count; ++i ) {
		double bottom = slotTop( i );
		double top = bottom - ITEMSPACING;
		painter->setPen( QPen( color, 1.5 ) );
		painter->drawLine( QPointF( x, top + 1 ), QPointF( x, bottom - 4 ) );
		painter->setPen( Qt::NoPen );
		painter->setBrush( color );
		painter->drawPolygon( QPolygonF() << QPointF( x - 4, bottom - 6 ) << QPointF( x + 4, bottom - 6 )
			<< QPointF( x, bottom - 1 ) );
	}
	painter->restore();
}



void Graph::viewSizeChanged( const QSize &size )
{
	viewHeight = size.height();
	QTimer::singleShot ( 1, this, SLOT(updateLength()) );
}



void Graph::rebuildGraph()
{
	setCurrentClip( currentClip );
}



void Graph::setCurrentClip( ClipViewItem *c )
{
	QList<QGraphicsItem*> list = items();
	while ( !list.isEmpty() ) {
		QGraphicsItem *it = list.takeFirst();
		removeItem( it );
		delete it;
	}
	selectedItem = NULL;
	currentThumb = NULL;
	currentClip = c;
	// the arrows of the background, which may be fewer
	update();
	if ( !currentClip ) {
		emit filterSelected( NULL, 0 );
		return;
	}
	
	// each one has room for its own name
	heights.clear();
	int count = isAudio ? c->getClip()->audioFilters.count() : c->getClip()->videoFilters.count();
	for ( int i = 0; i < count; ++i ) {
		QString name = isAudio ? c->getClip()->audioFilters.at( i )->getFilterName() : c->getClip()->videoFilters.at( i )->getFilterName();
		heights << GraphEffectItem::heightFor( name );
	}
	
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	currentThumb = new GraphThumb( c->getStartThumb() );
	addItem( currentThumb );
	currentThumb->setPos( 0, ITEMSPACING / 2 );
	int y = slotTop( 0 );
	GraphEffectItem *it = NULL;
	
	if ( isAudio ) {
		int index = currentClip->getClip()->audioFilters.currentIndex();
		for ( int i = 0; i < currentClip->getClip()->audioFilters.count(); ++i ) {
			QString icon = "sound";
			QString name = currentClip->getClip()->audioFilters.at( i )->getFilterName();
			QString id = currentClip->getClip()->audioFilters.at( i )->getIdentifier();
			for ( int j = 0; j < fc->audioFilters.count(); ++j ) {
				if ( fc->audioFilters[ j ].identifier == id ) {
					icon = fc->audioFilters[ j ].icon;
					break;
				}
			}
			GraphEffectItem *g = new GraphEffectItem( name, icon, i, heights.at( i ) );
			g->setBypassed( currentClip->getClip()->audioFilters.at( i )->isBypassed() );
			if ( i == index )
				it = g;
			addItem( g );
			g->setPos( 0, y );
			y += heights.at( i ) + ITEMSPACING;
		}
	}
	else {
		int index = currentClip->getClip()->videoFilters.currentIndex();
		for ( int i = 0; i < currentClip->getClip()->videoFilters.count(); ++i ) {
			QString icon = "lens";
			QString name = currentClip->getClip()->videoFilters.at( i )->getFilterName();
			QString id = currentClip->getClip()->videoFilters.at( i )->getIdentifier();
			for ( int j = 0; j < fc->videoFilters.count(); ++j ) {
				if ( fc->videoFilters[ j ].identifier == id ) {
					icon = fc->videoFilters[ j ].icon;
					break;
				}
			}
			GraphEffectItem *g = new GraphEffectItem( name, icon, i, heights.at( i ) );
			g->setBypassed( currentClip->getClip()->videoFilters.at( i )->isBypassed() );
			if ( i == index )
				it = g;
			addItem( g );
			g->setPos( 0, y );
			y += heights.at( i ) + ITEMSPACING;
		}
	}
	
	itemSelected( it );
	QTimer::singleShot ( 1, this, SLOT(updateLength()) );
}



void Graph::reloadCurrentFilter()
{
	QTimer::singleShot(1, this, SLOT(reload()));
}



void Graph::reload()
{
	if ( selectedItem )
		setCurrentClip( currentClip );
}



void Graph::itemSelected( GraphEffectItem *it )
{
	if ( selectedItem )
		selectedItem->setSelected( false );
	if ( it ) {
		it->setSelected (true );
		selectedItem = it;
		if ( isAudio )
			emit filterSelected( currentClip->getClip(), currentClip->getClip()->audioFilters.setCurrentIndex( it->index() ) );
		else
			emit filterSelected( currentClip->getClip(), currentClip->getClip()->videoFilters.setCurrentIndex( it->index() ) );
	}
	else {
		selectedItem = NULL;
		emit filterSelected( currentClip->getClip(), -1 );
	}
	
	if ( currentThumb && currentThumb->isSelected() ) {
		currentThumb->setSelected( false );
		showEffect( -1 ); 
	}
}



void Graph::itemDoubleClicked()
{
	if ( !selectedItem )
		return;
	
	int id = selectedItem->index();
	if ( currentThumb->isSelected() && id == currentEffectIndex ) {
		currentThumb->setSelected( false );
		emit showEffect( -1 );
	}
	else {
		currentThumb->setSelected( true );
		emit showEffect( id );
	}
	currentEffectIndex = id;
}



void Graph::hiddenEffect()
{
	if ( currentThumb )
		currentThumb->setSelected( false );
}



QList<GraphEffectItem*> Graph::effectItems()
{
	QMap<int, GraphEffectItem*> map;
	foreach ( QGraphicsItem *item, items() ) {
		GraphItem *g = (GraphItem*)item;
		if ( g->isEffect )
			map.insert( ((GraphEffectItem*)g)->index(), (GraphEffectItem*)g );
	}
	return map.values();
}



void Graph::toggleMark( GraphEffectItem *it )
{
	QList<GraphEffectItem*> list = effectItems();
	bool any = false;
	foreach ( GraphEffectItem *g, list )
		any |= g->isMarked();
	// the effect already selected is part of the new selection
	if ( !any && selectedItem && selectedItem != it )
		selectedItem->setMarked( true );
	it->setMarked( !it->isMarked() );
}



void Graph::clearMarks()
{
	foreach ( GraphEffectItem *g, effectItems() )
		g->setMarked( false );
}



QList< QSharedPointer<Filter> > Graph::filtersAt( const QList<int> &indexes )
{
	QList< QSharedPointer<Filter> > list;
	foreach ( int i, indexes ) {
		if ( isAudio )
			list.append( currentClip->getClip()->audioFilters.at( i ) );
		else
			list.append( currentClip->getClip()->videoFilters.at( i ) );
	}
	return list;
}



void Graph::effectRightClick( GraphEffectItem *it )
{
	QList<int> marked, all;
	foreach ( GraphEffectItem *g, effectItems() ) {
		all.append( g->index() );
		if ( g->isMarked() )
			marked.append( g->index() );
	}
	// a click out of the marked effects is about this one only
	if ( !it->isMarked() || marked.isEmpty() )
		marked = QList<int>() << it->index();

	QMenu menu;
	QAction *show = menu.addAction( tr("Show in timeline") );
	// disables them all, unless they are already
	bool disable = false;
	foreach ( const QSharedPointer<Filter> &f, filtersAt( marked ) )
		disable |= !f->isBypassed();
	QAction *bypass = menu.addAction( marked.count() > 1
		? (disable ? tr("Disable %1 effects") : tr("Enable %1 effects")).arg( marked.count() )
		: (disable ? tr("Disable") : tr("Enable")) );
	QAction *copy = menu.addAction( marked.count() > 1 ? tr("Copy %1 effects").arg( marked.count() ) : tr("Copy") );
	QAction *copyAll = all.count() > 1 ? menu.addAction( tr("Copy all effects") ) : NULL;
	QAction *del = menu.addAction( marked.count() > 1 ? tr("Delete %1 effects").arg( marked.count() ) : tr("Delete") );
	QAction *action = menu.exec( QCursor::pos() );
	if ( !action )
		return;
	if ( action == show ) {
		itemSelected( it );
		itemDoubleClicked();
	}
	else if ( action == bypass ) {
		bypassEffects( filtersAt( marked ), disable );
	}
	else if ( action == del ) {
		deleteEffects( marked );
	}
	else if ( action == copy ) {
		emit filterCopy( filtersAt( marked ), isAudio );
	}
	else if ( action == copyAll ) {
		emit filterCopy( filtersAt( all ), isAudio );
	}
}



void Graph::toggleBypass( GraphEffectItem *it )
{
	QList< QSharedPointer<Filter> > filters = filtersAt( QList<int>() << it->index() );
	bypassEffects( filters, !filters.first()->isBypassed() );
}



void Graph::bypassEffects( const QList< QSharedPointer<Filter> > &filters, bool bypass )
{
	if ( !currentClip )
		return;
	// later: the graph is rebuilt, and this is asked by one of its items
	Clip *clip = currentClip->getClip();
	QTimer::singleShot( 0, this, [this, clip, filters, bypass](){ emit filtersBypassed( clip, filters, bypass ); } );
}



void Graph::deleteSelected()
{
	QList<int> indexes;
	foreach ( GraphEffectItem *g, effectItems() ) {
		if ( g->isMarked() )
			indexes.append( g->index() );
	}
	if ( indexes.isEmpty() && selectedItem )
		indexes.append( selectedItem->index() );
	if ( currentClip && !indexes.isEmpty() )
		deleteEffects( indexes );
}



void Graph::deleteEffects( const QList<int> &indexes )
{
	// the graph is rebuilt, the items are gone after this
	emit filtersDeleted( currentClip->getClip(), filtersAt( indexes ) );
	emit showEffect( -1 );
	QTimer::singleShot ( 1, this, SLOT(rebuildGraph()) );
}



void Graph::updateLength()
{
	int maxlen = 0;
	QList<QGraphicsItem*> list = items();
	
	for ( int i = 0; i < list.count(); ++i ) {
		QGraphicsRectItem *it = (QGraphicsRectItem*)list.at( i );
		if ( it->pos().y() + it->rect().height() > maxlen )
			maxlen = it->pos().y() + it->rect().height();
	}
	
	maxlen += ICONSIZEHEIGHT;
	if ( maxlen < viewHeight )
		maxlen = viewHeight;
	
	setSceneRect( 0, 0, ICONSIZEWIDTH, maxlen );
	emit showVerticalScrollBar( maxlen > viewHeight );
}



void Graph::effectMoved( GraphEffectItem *it, qreal y )
{
	int i, j;

	QList<QGraphicsItem*> list = items();
	QList<GraphEffectItem*> dragList;
	for ( i = 0; i < list.count(); ++i ) {
		GraphItem *e = (GraphItem*)list.at(i);
		if ( e->isEffect && e != it ) {
			for ( j = 0; j < dragList.count(); ++j ) {
				if ( e->y() < dragList.at(j)->y() ) {
					dragList.insert( j, (GraphEffectItem*)e );
					break;
				}
			}
			if ( j == dragList.count() )
				dragList.append( (GraphEffectItem*)e );
		}
	}

	// the others, as they would be without it; it needs the room of its own height
	const QList<double> others = heightsOf( dragList );
	const qreal room = it->rect().height() + ITEMSPACING;
	y = qMax( y, topFor( 0, others ) );
	y = qMin( y, topFor( dragList.count(), others ) );

	for ( i = 0; i < dragList.count(); ++i ) {
		GraphEffectItem *g = dragList.at( i );
		qreal center = topFor( i, others );
		qreal offset = qAbs( center - y );
		qreal max = room / 2.0;
		if ( offset >= max ) {
			g->setY( topFor( i, others ) );
		}
		else {
			offset = room - (offset * room / max);
			for ( ; i < dragList.count(); ++i )
				dragList.at( i )->setY( topFor( i, others ) + offset );
			break;
		}
	}
	it->setY( y );		
}



void Graph::effectReleased( GraphEffectItem *it )
{
	int i, j, index = -1;
	
	QList<QGraphicsItem*> list = items();
	QList<GraphEffectItem*> dragList;
	for ( i = 0; i < list.count(); ++i ) {
		GraphItem *e = (GraphItem*)list.at(i);
		if ( e->isEffect ) {
			for ( j = 0; j < dragList.count(); ++j ) {
				if ( e->y() < dragList.at(j)->y() ) {
					dragList.insert( j, (GraphEffectItem*)e );
					break;
				}
			}
			if ( j == dragList.count() )
				dragList.append( (GraphEffectItem*)e );
		}
	}
	for ( i = 0; i < dragList.count(); ++i ) {
		GraphEffectItem *e = dragList.at(i);
		if ( e == it ) {
			index = i;
			break;
		}
	}
	
	if ( index != -1 ) {
		emit filterReordered( currentClip->getClip(), !isAudio, it->index(), index );
	}
}



void Graph::dragEnterEvent( QGraphicsSceneDragDropEvent *event )
{
	const QMimeData *mimeData = event->mimeData();
	if ( currentClip && mimeData->formats().contains( MIMETYPEEFFECT ) ) {
		dragList.clear();
		QList<QGraphicsItem*> list = items();
		for ( int i = 0; i < list.count(); ++i ) {
			GraphItem *g = (GraphItem*)list.at(i);
			if ( g->isEffect ) {
				int j = 0;
				for ( ; j < dragList.count(); ++j ) {
					if ( g->y() < dragList.at(j)->y() ) {
						dragList.insert( j, (GraphEffectItem*)g );
						break;
					}
				}
				if ( j == dragList.count() )
					dragList.append( (GraphEffectItem*)g );
			}
		}
		event->accept();
	}
	else
		QGraphicsScene::dragEnterEvent( event );
}



void Graph::dragMoveEvent( QGraphicsSceneDragDropEvent *event )
{
	const QMimeData *mimeData = event->mimeData();
	if ( currentClip && mimeData->formats().contains( MIMETYPEEFFECT ) ) {
		qreal y = event->scenePos().y();
		if ( y <= (ITEMSPACING + ICONSIZEHEIGHT) / 2.0 ) {
			QGraphicsScene::dragMoveEvent( event );
			return;
		}
		// an effect of the library, whose name has one line for now
		const QList<double> others = heightsOf( dragList );
		const qreal room = GraphEffectItem::heightFor( "M" ) + ITEMSPACING;
		for ( int i = 0; i < dragList.count(); ++i ) {
			GraphEffectItem *g = dragList.at( i );
			qreal center = topFor( i, others );
			qreal offset = qAbs( center - y );
			qreal max = room / 2.0;
			if ( offset >= max ) {
				g->setY( topFor( i, others ) );
			}
			else {
				offset = room - (offset * room / max);
				for ( ; i < dragList.count(); ++i )
					dragList.at( i )->setY( topFor( i, others ) + offset );
				break;
			}
		}
		event->accept();
	}
	else
		QGraphicsScene::dragMoveEvent( event );
}



void Graph::dragLeaveEvent( QGraphicsSceneDragDropEvent *event )
{
	const QMimeData *mimeData = event->mimeData();
	if ( currentClip && mimeData->formats().contains( MIMETYPEEFFECT ) ) {
		const QList<double> others = heightsOf( dragList );
		for ( int i = 0; i < dragList.count(); ++i )
			dragList.at( i )->setY( topFor( i, others ) );
	}
	QGraphicsScene::dragLeaveEvent( event );
}



void Graph::dropEvent( QGraphicsSceneDragDropEvent *event )
{
	const QMimeData *mimeData = event->mimeData();
	if ( currentClip && mimeData->formats().contains( MIMETYPEEFFECT ) ) {
		QString fx = mimeData->data( MIMETYPEEFFECT ).data();
		qreal y = event->scenePos().y();
		int index = -1;
		for ( int i = 0; i < dragList.count(); ++i ) {
			if ( y <= dragList.at( i )->y() + (dragList.at( i )->rect().height() / 2.0) ) {
				index = i;
				break;
			}
		}
		emit filterAdded( currentClip, fx, index );
		event->accept();
	}
	else
		QGraphicsScene::dropEvent( event );
}
