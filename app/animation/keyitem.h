#ifndef KEYITEM_H
#define KEYITEM_H

#include <QGraphicsRectItem>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneHoverEvent>
#include <QCoreApplication>
#include <QPainter>

#include "engine/parameter.h"

#define SNAPWIDTH 12
#define HALFKEYSIZE 5



class AnimItem;



class KeyItem : public QGraphicsRectItem
{
	Q_DECLARE_TR_FUNCTIONS(KeyItem)
public:
	KeyItem( AnimItem *parent );
	void setSelected( bool b );
	void setMarked( bool b ); // part of the selection of keys (copy, group move), not the key at the cursor
	void setKeyType( int type ); // AnimationKey::type: square = constant, diamond = linear, triangle = ease in (pointing right) or out (left), circle = ease in/out
	void updateCursor( Qt::KeyboardModifiers modifiers, bool dragging );

	// color of the curve and shape of the key for an interpolation type (also used by the type buttons of the editor)
	static QColor typeColor( int type );
	static void drawShape( QPainter *painter, int type, const QRectF &r );
	
	void paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget );
	
protected:
	void mousePressEvent( QGraphicsSceneMouseEvent *event );
	void mouseMoveEvent( QGraphicsSceneMouseEvent *event );
	void mouseReleaseEvent( QGraphicsSceneMouseEvent *event );
	void mouseDoubleClickEvent( QGraphicsSceneMouseEvent *event );
	void hoverEnterEvent( QGraphicsSceneHoverEvent *event );
	void hoverMoveEvent( QGraphicsSceneHoverEvent *event );
	
private:
	QString toolTipText();

	QPen normalPen, selectionPen;
	QBrush normalBrush, selectionBrush;
	bool selected;
	bool marked;
	int keyType;
	AnimItem *anim;
	
	QPointF moveStartPosition;
	QPointF moveStartMouse;
	bool firstMove;

};

#endif // KEYITEM_H
