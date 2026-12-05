#ifndef TRACKMARGIN_H
#define TRACKMARGIN_H

#include <QWidget>

#define TRACKMARGINWIDTH 14



class QGraphicsView;



// The margin at the left of the tracks: it shows the active track, and a click
// in it chooses it.
class TrackMargin : public QWidget
{
public:
	TrackMargin( QGraphicsView *v );

protected:
	void paintEvent( QPaintEvent *event );
	void mousePressEvent( QMouseEvent *event );
	void enterEvent( QEvent *event );
	void leaveEvent( QEvent *event );

private:
	QGraphicsView *view;
};

#endif // TRACKMARGIN_H
