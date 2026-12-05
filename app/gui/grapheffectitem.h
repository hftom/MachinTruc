#ifndef GRAPHEFFECTITEM_H
#define GRAPHEFFECTITEM_H

#include <QApplication>
#include <QGraphicsRectItem>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>

#include "engine/thumbnailer.h"
#include "graph.h"



class GraphItem : public QGraphicsRectItem
{
public:
	GraphItem( bool fx ) : QGraphicsRectItem(), isEffect( fx ), selected( false ) {
		lastTime = QDateTime::currentDateTime();
	}
	bool isSelected() { return selected; }
	
	bool isEffect;
	
protected:
	QDateTime lastTime;
	bool selected;
};



class GraphThumb : public GraphItem
{
public:
	GraphThumb( QImage &img ) : GraphItem( false ), thumb( img ) {
		setRect( 0, 0, ICONSIZEWIDTH, ICONSIZEHEIGHT );
	}
	void paint( QPainter *painter, const QStyleOptionGraphicsItem*, QWidget* ) {
		QRectF inside = rect();
		painter->save();
		painter->setRenderHints( QPainter::Antialiasing | QPainter::SmoothPixmapTransform );
		QPainterPath shape;
		shape.addRoundedRect( inside, 4, 4 );
		painter->save();
		painter->setClipPath( shape );
		painter->drawImage( inside, thumb );
		painter->restore();
		// yellow while an effect is shown in the timeline
		double width = selected ? 2 : 1;
		painter->setPen( QPen( selected ? QColor( 255, 220, 0 ) : QColor( "#777777" ), width ) );
		painter->setBrush( Qt::NoBrush );
		painter->drawRoundedRect( inside.adjusted( width / 2, width / 2, -width / 2, -width / 2 ), 4, 4 );
		painter->restore();
	}
	void setSelected( bool b ) {
		selected = b;
		update();
	}
	
protected:
	void mousePressEvent( QGraphicsSceneMouseEvent *event ) {
		if ( event->buttons() & Qt::LeftButton ) {
			QDateTime old = lastTime;
			lastTime = QDateTime::currentDateTime();
			if ( old.msecsTo( lastTime ) <= qApp->doubleClickInterval() ) {
				Graph* g = (Graph*)scene();
				g->itemDoubleClicked();
			}
		}
	}
	
private:
	QImage thumb;
};



class GraphEffectItem : public GraphItem
{
public:
	// the picture of the effect with its name under it
	GraphEffectItem( QString name, QString icon, int id, double height );
	// what this name needs, with the picture
	static double heightFor( const QString &name );
	void paint( QPainter *painter, const QStyleOptionGraphicsItem*, QWidget* );
	void setSelected( bool b );
	int index() { return filterIndex; }
	// marked with Ctrl+click, to be copied together
	void setMarked( bool b ) { marked = b; update(); }
	bool isMarked() { return marked; }
	void setBypassed( bool b ) { bypassed = b; update(); }
	bool isBypassed() { return bypassed; }
	// the dot which disables and enables the effect
	static QRectF dotRect() { return QRectF( 2, 2, 14, 14 ); }
	
protected:
	void mousePressEvent( QGraphicsSceneMouseEvent *event );
	void mouseMoveEvent( QGraphicsSceneMouseEvent *event );
	void mouseReleaseEvent( QGraphicsSceneMouseEvent *event );
	
private:
	QImage image, greyImage;
	QString text;
	int filterIndex;
	
	double mouseOffset, moveStart;
	bool mouseFirstMove;
	
	bool marked;
	bool bypassed;
	// the press has marked the item: no drag
	bool marking;
};

#endif // GRAPHEFFECTITEM_H