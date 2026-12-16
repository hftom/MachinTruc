#ifndef MONITORSWITCH_H
#define MONITORSWITCH_H

#include <QToolButton>
#include <QColor>



// What the player shows: a source (left) or the timeline (right). A checkable tool button
// (checked is the timeline) drawn as two segments, the one shown being lit in the color
// that also frames the picture. A click on a segment goes to it, and does nothing on the one shown.
class MonitorSwitch : public QToolButton
{
	Q_OBJECT
public:
	MonitorSwitch( QWidget *parent = 0 );

	static QColor sourceColor() { return QColor( 70, 150, 255 ); }
	static QColor timelineColor() { return QColor( 255, 150, 40 ); }
	static QColor demoColor() { return QColor( 110, 200, 90 ); }

	QSize sizeHint() const;
	QSize minimumSizeHint() const { return sizeHint(); }

protected:
	void paintEvent( QPaintEvent *event );
	void mousePressEvent( QMouseEvent *event );
	void mouseReleaseEvent( QMouseEvent *event );
	void mouseMoveEvent( QMouseEvent *event );
	void leaveEvent( QEvent *event );

private:
	// the segment under the pointer, -1 if none
	int segmentAt( const QPoint &pos ) const;
	QString sourceText() const { return tr("Source"); }
	QString timelineText() const { return tr("Timeline"); }

	int hovered;
};

#endif // MONITORSWITCH_H
