#include <QApplication>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEventLoop>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPointer>

#include "appdrag.h"



int AppDrag::runningCount = 0;



AppDrag::AppDrag( QMimeData *data, const QPixmap &pixmap )
	: mime( data ),
	icon( NULL ),
	target( NULL ),
	ok( false ),
	cursorSet( false )
{
	if ( !pixmap.isNull() ) {
		// beside the pointer, not under it: the widget under the pointer is looked for
		icon = new QLabel( NULL, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowTransparentForInput );
		icon->setAttribute( Qt::WA_ShowWithoutActivating );
		icon->setAttribute( Qt::WA_TransparentForMouseEvents );
		icon->setPixmap( pixmap );
		icon->setWindowOpacity( 0.8 );
		icon->resize( pixmap.size() );
	}
	QApplication::setOverrideCursor( QCursor( Qt::ForbiddenCursor ) );
	cursorSet = true;
}



AppDrag::~AppDrag()
{
	leave();
	if ( cursorSet )
		QApplication::restoreOverrideCursor();
	delete icon;
	delete mime;
}



void AppDrag::leave()
{
	if ( target ) {
		QDragLeaveEvent event;
		QApplication::sendEvent( target, &event );
		target = NULL;
	}
	ok = false;
}



void AppDrag::move( const QPoint &global )
{
	if ( icon ) {
		icon->move( global + QPoint( 14, 14 ) );
		if ( !icon->isVisible() )
			icon->show();
	}
	moveOver( QApplication::widgetAt( global ), global );
}



void AppDrag::moveOver( QWidget *under, const QPoint &global )
{
	while ( under && !under->acceptDrops() )
		under = under->parentWidget();
	if ( under != target ) {
		leave();
		if ( under ) {
			QDragEnterEvent enter( under->mapFromGlobal( global ), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier );
			enter.ignore();
			QApplication::sendEvent( under, &enter );
			// as Qt does: the widget is the target even if it does not take it, and is asked again at each move
			target = under;
			ok = enter.isAccepted();
		}
	}
	if ( target ) {
		QDragMoveEvent event( target->mapFromGlobal( global ), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier );
		event.ignore();
		QApplication::sendEvent( target, &event );
		ok = event.isAccepted();
	}
	QApplication::changeOverrideCursor( QCursor( ok ? Qt::DragCopyCursor : Qt::ForbiddenCursor ) );
}



Qt::DropAction AppDrag::drop( const QPoint &global )
{
	move( global );
	return finish( global );
}



Qt::DropAction AppDrag::dropOver( QWidget *under, const QPoint &global )
{
	moveOver( under, global );
	return finish( global );
}



Qt::DropAction AppDrag::finish( const QPoint &global )
{
	Qt::DropAction done = Qt::IgnoreAction;
	if ( target && ok ) {
		QDropEvent event( target->mapFromGlobal( global ), Qt::CopyAction, mime, Qt::NoButton, Qt::NoModifier );
		event.ignore();
		QPointer<QWidget> where = target;
		// the widgets may begin another drag, or close
		target = NULL;
		QApplication::sendEvent( where, &event );
		if ( event.isAccepted() )
			done = Qt::CopyAction;
	}
	else
		leave();
	return done;
}



void AppDrag::cancel()
{
	leave();
}



namespace {

// the events of the mouse and of the keyboard while a drag is running
class DragFilter : public QObject
{
public:
	DragFilter( AppDrag *d, QEventLoop *l ) : result( Qt::IgnoreAction ), drag( d ), loop( l ) {}
	Qt::DropAction result;

protected:
	bool eventFilter( QObject *, QEvent *event )
	{
		switch ( event->type() ) {
		case QEvent::MouseMove:
			drag->move( static_cast<QMouseEvent*>( event )->globalPos() );
			return true;
		case QEvent::MouseButtonRelease:
			if ( static_cast<QMouseEvent*>( event )->button() == Qt::LeftButton ) {
				result = drag->drop( static_cast<QMouseEvent*>( event )->globalPos() );
				loop->quit();
			}
			return true;
		case QEvent::MouseButtonPress:
		case QEvent::MouseButtonDblClick:
		case QEvent::Wheel:
		case QEvent::ContextMenu:
			return true;
		case QEvent::KeyPress:
			if ( static_cast<QKeyEvent*>( event )->key() == Qt::Key_Escape )
				loop->quit();
			return true;
		case QEvent::KeyRelease:
			return true;
		default:
			return false;
		}
	}

private:
	AppDrag *drag;
	QEventLoop *loop;
};

}



Qt::DropAction AppDrag::exec( QWidget *source, QMimeData *data, const QPixmap &pixmap )
{
	AppDrag drag( data, pixmap );
	++runningCount;
	QEventLoop loop;
	DragFilter filter( &drag, &loop );
	QPointer<QWidget> guard( source );
	source->grabMouse();
	qApp->installEventFilter( &filter );
	drag.move( QCursor::pos() );
	loop.exec();
	qApp->removeEventFilter( &filter );
	if ( guard )
		guard->releaseMouse();
	--runningCount;
	return filter.result;
}
