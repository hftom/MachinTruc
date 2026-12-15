#ifndef FOCUSGUARD_H
#define FOCUSGUARD_H

#include <QAbstractSpinBox>
#include <QApplication>
#include <QEvent>
#include <QLineEdit>
#include <QObject>
#include <QWidget>



// Almost nothing of the window takes the focus: the keys belong to the shortcuts.
// A field being typed in is the exception, and a click on the timeline, the player,
// a list or a button, which take no focus, would leave the cursor in it and the keys
// with it. The typing ends with that click.
class FocusGuard : public QObject
{
public:
	FocusGuard( QObject *parent = 0 ) : QObject( parent ) {}

	static bool isField( QWidget *w )
	{
		return qobject_cast<QLineEdit*>( w ) || qobject_cast<QAbstractSpinBox*>( w );
	}

protected:
	bool eventFilter( QObject *o, QEvent *e )
	{
		if ( e->type() != QEvent::MouseButtonPress || !o->isWidgetType() )
			return false;
		QWidget *clicked = static_cast<QWidget*>( o );
		QWidget *typing = QApplication::focusWidget();
		// only the field of the window that is clicked: a menu or a dialog goes its own way
		if ( !typing || !isField( typing ) || clicked->window() != typing->window() )
			return false;
		// the field itself, and what is part of it: the button that clears it, the arrows of a spin box
		if ( clicked == typing || typing->isAncestorOf( clicked ) )
			return false;
		// what takes the focus on a click does it by itself
		QWidget *target = clicked;
		while ( target->focusProxy() )
			target = target->focusProxy();
		if ( target->focusPolicy() & Qt::ClickFocus )
			return false;
		typing->clearFocus();
		return false;
	}
};

#endif // FOCUSGUARD_H
