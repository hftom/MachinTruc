#ifndef CURVEEDITOR_H
#define CURVEEDITOR_H

#include <QBoxLayout>
#include <QComboBox>
#include <QToolButton>

#include "vfx/curves.h"
#include "parameterwidget.h"



// Where the points of one curve are placed.
class CurveCanvas : public QWidget
{
	Q_OBJECT
public:
	CurveCanvas( CurveSet *s, QWidget *parent = 0 );

	void setChannel( int c );
	QSize sizeHint() const { return QSize( 260, 260 ); }

signals:
	void changed();

protected:
	void paintEvent( QPaintEvent* );
	void mousePressEvent( QMouseEvent *e );
	void mouseMoveEvent( QMouseEvent *e );
	void mouseReleaseEvent( QMouseEvent *e );

private:
	QRectF area() const;
	QPointF toWidget( const QPointF &p ) const;
	QPointF toCurve( const QPointF &p ) const;
	int pointAt( const QPointF &pos ) const;

	CurveSet *set;
	int channel;
	int dragged;
};



class CurveEditor : public ParameterWidget
{
	Q_OBJECT
public:
	CurveEditor( QWidget *parent, Parameter *p );
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

private slots:
	void channelChanged( int c );
	void curveChanged();
	void reset();

private:
	CurveSet set;
	QComboBox *combo;
	CurveCanvas *canvas;
	QBoxLayout *box;
};

#endif // CURVEEDITOR_H
