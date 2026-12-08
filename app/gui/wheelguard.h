#ifndef WHEELGUARD_H
#define WHEELGUARD_H

#include <QObject>
#include <QEvent>
#include <QWheelEvent>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QCoreApplication>

#include "filter/filterwidget.h"



// The wheel over the settings of an effect never changes a value, focused field or not: it scrolls the page.
// It is too easily turned by accident while scrolling, and the change goes unnoticed.
class WheelGuard : public QObject
{
public:
	WheelGuard( QObject *parent = 0 ) : QObject( parent ) {}

	static bool guarded( QObject *o )
	{
		if ( !qobject_cast<QAbstractSlider*>( o ) && !qobject_cast<QAbstractSpinBox*>( o ) && !qobject_cast<QComboBox*>( o ) )
			return false;
		for ( QWidget *w = static_cast<QWidget*>( o )->parentWidget(); w; w = w->parentWidget() ) {
			if ( qobject_cast<FilterWidget*>( w ) )
				return true;
		}
		return false;
	}

protected:
	bool eventFilter( QObject *o, QEvent *e )
	{
		if ( e->type() != QEvent::Wheel || !guarded( o ) )
			return false;
		QWidget *w = static_cast<QWidget*>( o );
		// to what is behind, as if the field was not there
		if ( w->parentWidget() ) {
			QWheelEvent *we = static_cast<QWheelEvent*>( e );
			QWheelEvent forward( we->position() + QPointF( w->pos() ), we->globalPosition(), we->pixelDelta(), we->angleDelta(), we->buttons(), we->modifiers(), we->phase(), we->inverted() );
			QCoreApplication::sendEvent( w->parentWidget(), &forward );
		}
		return true;
	}
};

#endif // WHEELGUARD_H
