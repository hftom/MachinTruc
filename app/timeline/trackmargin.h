#ifndef TRACKMARGIN_H
#define TRACKMARGIN_H

#include <QWidget>

// the marker of the active track, then the buttons of the sound and of the picture
#define TRACKMARKWIDTH 14
#define TRACKMARGINWIDTH 32



class QGraphicsView;



// The margin at the left of the tracks: it shows the active track, and a click
// in it chooses it. Two buttons cut the sound and the picture of the track.
class TrackMargin : public QWidget
{
public:
	TrackMargin( QGraphicsView *v );

protected:
	void paintEvent( QPaintEvent *event );
	void mousePressEvent( QMouseEvent *event );
	void mouseMoveEvent( QMouseEvent *event );
	bool event( QEvent *event );
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	void enterEvent( QEnterEvent *event );
#else
	void enterEvent( QEvent *event );
#endif
	void leaveEvent( QEvent *event );

private:
	// the button of the sound or of the picture of a track, in the coordinates of the margin
	QRectF button( int track, bool video ) const;
	// the track and the kind of button at a point of the margin, -1 if none
	int buttonAt( const QPoint &p, bool &video ) const;

	QGraphicsView *view;
};

#endif // TRACKMARGIN_H
