#ifndef APPDRAG_H
#define APPDRAG_H

#include <QMimeData>
#include <QPixmap>
#include <QPoint>
#include <QWidget>

class QLabel;



// A drag and drop inside the application, in place of QDrag. The platform one gives the wrong cursor here (forbidden
// all along, though the drop is accepted) under X11 on a Wayland desktop. This one sends the widgets the same events,
// and shows the cursor of what they answered.
class AppDrag
{
public:
	// takes the data
	AppDrag( QMimeData *data, const QPixmap &pixmap = QPixmap() );
	~AppDrag();

	// Runs until the button is released or Escape is pressed; for the one called from a mouse event of the widget
	// which starts the drag. The action made: Qt::CopyAction, or Qt::IgnoreAction if nothing took it.
	static Qt::DropAction exec( QWidget *source, QMimeData *data, const QPixmap &pixmap = QPixmap() );

	// whether a drag is running: what is done by its drop must not open a dialog before it ends,
	// the drag holding the mouse and keeping the clicks for itself
	static bool running() { return runningCount > 0; }

	// the steps of the drag, with positions on the screen
	void move( const QPoint &global );
	// the same when the widget under the pointer is known
	void moveOver( QWidget *under, const QPoint &global );
	Qt::DropAction drop( const QPoint &global );
	Qt::DropAction dropOver( QWidget *under, const QPoint &global );
	void cancel();
	// whether what is under the pointer takes the drop
	bool accepted() const { return target && ok; }

private:
	static int runningCount;
	Qt::DropAction finish( const QPoint &global );
	void leave();

	QMimeData *mime;
	QLabel *icon;
	QWidget *target;
	bool ok;
	bool cursorSet;
};

#endif // APPDRAG_H
