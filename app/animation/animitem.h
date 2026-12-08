#ifndef ANIMITEM_H
#define ANIMITEM_H

#include <QHash>
#include <QElapsedTimer>
#include <QTimer>
#include <QPair>
#include <QSet>

#include "engine/parameter.h"
#include "engine/clip.h"
#include "gui/filter/filterwidget.h"
#include "keyitem.h"

#define MARGINX 10 // pixels left of the first frame and right of the last one, to see the cursor and the keys there



class AnimItem : public QObject, public QGraphicsRectItem
{
	Q_OBJECT
public:
	// what the pointer is over, a HintBar::Context
	void hover( int context ) { emit hovered( context ); }
	AnimItem();

	void setCursorPos( double pts, bool isPlaying );

	void itemSelected( KeyItem *it );
	void itemMove( KeyItem *it, QPointF mouse, QPointF startPos, QPointF startMouse );
	void keyDoubleClicked( KeyItem *it );
	void setKeyTypeAtCursor( int type );
	void keyDeleteRequested( KeyItem *it );
	void keyDragStarted( KeyItem *it, Qt::KeyboardModifiers modifiers );
	void toggleMark( KeyItem *it ); // in or out of the selection
	void keyReleased();
	bool keyIsEnd( KeyItem *it ) { int i = keys.indexOf( it ); return i == 0 || i == keys.count() - 1; }
	void seekToKey( KeyItem *it );
	void gotoKey( int direction ); // the cursor goes to the previous (<0) or next (>0) key
	void deleteKeyAtCursor(); // the selected keys, or the one at the cursor
	void setFrameDuration( double d ) { frameDuration = d; }
	void setScrollX( double x ) { scrollX = x; update(); } // the view was scrolled (scene coordinates of its left edge)

	// the item reaches the top of the view: the scroll bar is above the graph
	QRectF boundingRect() const;
	QPainterPath shape() const;
	void paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget );
	void setSize( const QSize &size );

	void setCurrentParam( FilterWidget *f, ParameterWidget *pw, Parameter *p );
	void removeGraph();
	void setGhosts( const QList<Parameter*> &params, const QList<QColor> &colors );
	bool refresh( Parameter *p );
	bool filterDeleted( Clip *c, QSharedPointer<Filter> f );
	void ovdUpdate( QList<OVDUpdateMessage> msg );
	void quitEditor();

protected:
	bool eventFilter( QObject *obj, QEvent *event );
	void hoverMoveEvent( QGraphicsSceneHoverEvent *event );
	void hoverLeaveEvent( QGraphicsSceneHoverEvent *event );
	void mouseDoubleClickEvent( QGraphicsSceneMouseEvent *event );
	void mousePressEvent( QGraphicsSceneMouseEvent *event );
	void mouseMoveEvent( QGraphicsSceneMouseEvent *event );
	void mouseReleaseEvent( QGraphicsSceneMouseEvent *event );
	void wheelEvent( QGraphicsSceneWheelEvent *event );

private:
	void reset();
	void relayout();
	double maxZoom();
	void zoomAt( double factor, double sceneX );
	void scrollTo( double x );
	void ensureCursorVisible();
	double plotWidth() { return qMax( 1.0, rect().width() - 2 * MARGINX ); } // from the first frame to the last one
	double timeToX( double t ) { return MARGINX + t * plotWidth(); } // item coordinates
	double xToTime( double x ) { return ( x - MARGINX ) / plotWidth(); }
	double alignPts( double pts );
	double animSpan( QSharedPointer<Filter> f );
	double ptsToTime( QSharedPointer<Filter> f, double pts );
	double timeToPts( QSharedPointer<Filter> f, double x );
	QRectF scrollThumb(); // in scene coordinates
	void updateCursor();
	int keyAtCursor( bool create );
	int createKeyAt( double x );
	void selectIndex( int index );
	void syncSelection();
	void setKeyValue( int index, double value );
	double snapTime( double v, double width );
	void paintGrid( QPainter *painter, int w, int h );
	void paintGraph( QPainter *painter, Parameter *p, int w, int h, const QColor *color );
	void buildKeys();
	void commitEdit( bool mergeable );
	void setKeyType( int index, int type );
	void applyKeyType( const QList<int> &indices, int type );
	void notifyKeyType( int index );
	QList< QPair<Parameter*, int> > syncedKeysAt( double x, bool interiorOnly );
	void insertSyncedKeys( double x );
	static void propagateConstantData( Parameter *p, int index );
	void propagateConstant( int index );
	void seekFromX( double x );

	// selection of keys (marked), copied and pasted at the cursor
	void setMarks( const QSet<int> &m );
	void clearMarks() { setMarks( QSet<int>() ); }
	void selectAllKeys();
	QList<int> targetKeys(); // the marked keys, or the key at the cursor
	bool copyKeys();
	void cutKeys();
	void pasteKeys();
	void removeKey( int index ); // without an undo step
	void groupMove( KeyItem *it, QPointF mouse, QPointF startPos, QPointF startMouse );
	bool editorHasKeyboard();
	void sendValue( double val, bool refresh = true );

	Parameter *currentParam;
	ParameterWidget *currentParamWidget;
	FilterWidget *currentFilterWidget;
	QList<KeyItem*> keys;
	int currentKeyIndex;
	double lastPts;
	bool timeDragged; // the dragged key moved in time: at the release the cursor and the video go to it
	int dragIndex;
	KeyItem *draggedKey;
	// the drag of a key is over: it goes with the keys which are deleted or built again
	void forgetDrag();
	bool draggingKey; // frames of the previous position still come back after a seek: the cursor ignores them while dragging
	QElapsedTimer dragEnd;
	double frameDuration; // microseconds: a key within a frame of the cursor is at the cursor
	bool draggingCursor;
	QList<Parameter*> ghostParams; // other parameters shown behind the edited one
	QList<QColor> ghostColors;
	QHash<Parameter*, QList<AnimationKey> > committed; // the graphs as of the last undo step
	double height; // height of the view
	double viewWidth; // width of the view, the item is zoom times wider
	double zoom; // 1 = the whole effect fits in the view
	bool draggingBar; // the thumb of the scroll bar is dragged
	double barGrab; // from the left of the thumb to the mouse
	double scrollX; // scene coordinates of the left edge of the view
	QSet<int> marked; // indices of the selected keys of the edited parameter
	bool groupDrag; // the dragged key belongs to the selection: all the selected keys move
	QHash<Parameter*, QList<AnimationKey> > dragBase; // the graphs when the group drag started
	bool rubberBanding; // a rectangle selects keys
	bool rubberAdd; // Shift: the keys of the rectangle are added to the selection
	QSet<int> rubberBase; // selection when the rectangle started
	QPointF rubberStart;
	QRectF rubberRect;
	double cursorPos; // normalized position of the playback cursor in the clip, <0 or >1 when outside

private slots:
	void deleteKey( int index );
	void keyValueChanged( Parameter *p, QVariant val );

signals:
	void hovered( int );
	void ovdValueChanged(ParameterWidget *exclude);
	void updateFrame();
	void seekTo( double pts );
	void viewChanged( double width, double scroll ); // zoom or scroll to apply to the view
	void keyTypeChanged( int type ); // interpolation of the selected key (AnimationKey::type), -1 if none
	void animUndoCommand( QSharedPointer<Filter> f, QList<AnimationChange> changes, bool mergeable );
};

#endif // ANIMITEM_H
