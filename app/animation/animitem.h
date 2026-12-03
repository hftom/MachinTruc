#ifndef ANIMITEM_H
#define ANIMITEM_H

#include "engine/parameter.h"
#include "engine/clip.h"
#include "gui/filter/filterwidget.h"
#include "keyitem.h"



class AnimItem : public QObject, public QGraphicsRectItem
{
	Q_OBJECT
public:
	AnimItem();

	void setCursorPos( double pts, bool isPlaying );

	void itemSelected( KeyItem *it );
	void itemMove( KeyItem *it, QPointF mouse, QPointF startPos, QPointF startMouse );
	void keyDoubleClicked( KeyItem *it );
	void keyDeleteRequested( KeyItem *it );
	void keyReleased();

	void paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget );
	void setSize( const QSize &size );

	void setCurrentParam( FilterWidget *f, ParameterWidget *pw, Parameter *p );
	void removeGraph();
	bool refresh( Parameter *p );
	bool filterDeleted( Clip *c, QSharedPointer<Filter> f );
	void ovdUpdate( QList<OVDUpdateMessage> msg );
	void quitEditor();

protected:
	void mouseDoubleClickEvent( QGraphicsSceneMouseEvent *event );
	void mousePressEvent( QGraphicsSceneMouseEvent *event );
	void mouseMoveEvent( QGraphicsSceneMouseEvent *event );
	void mouseReleaseEvent( QGraphicsSceneMouseEvent *event );

private:
	void reset();
	void updateCursor();
	void paintGrid( QPainter *painter, int w, int h );
	void buildKeys();
	void commitEdit( bool mergeable );
	void propagateConstant( int index );
	void seekFromX( double x );
	void sendValue( double val );

	Parameter *currentParam;
	ParameterWidget *currentParamWidget;
	FilterWidget *currentFilterWidget;
	QList<KeyItem*> keys;
	int currentKeyIndex;
	double lastPts;
	bool draggingCursor;
	QList<AnimationKey> committedKeys; // the graph as of the last undo step
	double cursorPos; // normalized position of the playback cursor in the clip, <0 or >1 when outside

private slots:
	void deleteKey( int index );
	void keyValueChanged( Parameter *p, QVariant val );

signals:
	void ovdValueChanged(ParameterWidget *exclude);
	void updateFrame();
	void seekTo( double pts );
	void animUndoCommand( QSharedPointer<Filter> f, Parameter *p, QList<AnimationKey> oldKeys, QList<AnimationKey> newKeys, bool mergeable );
};

#endif // ANIMITEM_H
