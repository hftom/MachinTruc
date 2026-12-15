#ifndef SIDEBUTTON_H
#define SIDEBUTTON_H

#include <QToolButton>



// A button for a vertical bar, as big as the tabs: as tall as its own text turned by 90 degrees
// (read from the bottom to the top, like the tabs on the left of a window) and
// its icon under it. Otherwise a tool button: checkable, exclusive, clicked.
class SideButton : public QToolButton
{
	Q_OBJECT
public:
	SideButton( QWidget *parent = 0 );

	QSize sizeHint() const;
	QSize minimumSizeHint() const { return sizeHint(); }

protected:
	void paintEvent( QPaintEvent *event );
};

#endif //SIDEBUTTON_H
