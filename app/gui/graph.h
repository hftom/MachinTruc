#ifndef GRAPH_H
#define GRAPH_H

#include <QGraphicsScene>
#include <QPainter>

#include "timeline/clipviewitem.h"
#include "engine/thumbnailer.h"


class GraphThumb;
class GraphEffectItem;



class Graph : public QGraphicsScene
{
	Q_OBJECT
public:
	Graph( bool audio = false );
	
	void setCurrentClip( ClipViewItem *c );
	ClipViewItem *getClip() { return currentClip; }
	void effectMoved( GraphEffectItem *it, qreal y );
	void effectReleased( GraphEffectItem *it );
	void itemDoubleClicked();
	// effects marked to be copied together
	void toggleMark( GraphEffectItem *it );
	void clearMarks();
	
	void hiddenEffect();
	// the effects marked, or else the selected one
	void deleteSelected();
	// disables this effect, or enables it again
	void toggleBypass( GraphEffectItem *it );
	// whether the Delete key is for the effects: shown on the selected one
	void setHasKeys( bool b ) { keys = b; update(); }
	bool hasKeys() const { return keys; }
	
public slots:
	void viewSizeChanged( const QSize &size );
	void itemSelected( GraphEffectItem *it );
	void effectRightClick( GraphEffectItem *it );
	void reloadCurrentFilter();
	
protected:
	void drawBackground( QPainter *painter, const QRectF &rect );
	void dragEnterEvent( QGraphicsSceneDragDropEvent *event );
	void dragMoveEvent( QGraphicsSceneDragDropEvent *event );
	void dragLeaveEvent( QGraphicsSceneDragDropEvent *event );
	void dropEvent( QGraphicsSceneDragDropEvent *event );

private slots:
	void reload();
	void updateLength();
	void rebuildGraph();
	
private:
	// in the order of the effects
	QList<GraphEffectItem*> effectItems();
	QList< QSharedPointer<Filter> > filtersAt( const QList<int> &indexes );
	void deleteEffects( const QList<int> &indexes );
	// where the effect of this rank is, from the top of its picture: under the ones before it, each with the height of its own name
	double slotTop( int rank ) const { return topFor( rank, heights ); }
	static double topFor( int rank, const QList<double> &heights );
	// the heights of the effects in the list, which are not in the order of the clip while one is being moved
	static QList<double> heightsOf( const QList<GraphEffectItem*> &items );
	void bypassEffects( const QList< QSharedPointer<Filter> > &filters, bool bypass );

	bool isAudio;
	// of each effect with its name, in the order of the clip
	QList<double> heights;
	bool keys;
	int viewHeight;
	ClipViewItem *currentClip;
	GraphThumb *currentThumb;
	int currentEffectIndex;
	GraphEffectItem *selectedItem;
	QList<GraphEffectItem*> dragList;
	
signals:
	void filterSelected( Clip*, int index );
	void filtersDeleted( Clip*, QList< QSharedPointer<Filter> > );
	void filterAdded( ClipViewItem*, QString, int );
	void filterReordered( Clip *c, bool video, int index, int newIndex );
	void filtersBypassed( Clip*, QList< QSharedPointer<Filter> >, bool bypass );
	void showVerticalScrollBar( bool );
	void showEffect( int index );
	void filterCopy(QList< QSharedPointer<Filter> >, bool isAudio);
};

#endif // GRAPH_H