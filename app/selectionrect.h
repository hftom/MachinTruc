#ifndef SELECTIONRECT_H
#define SELECTIONRECT_H

#include <QBrush>
#include <QColor>
#include <QPen>



// The rectangle drawn with the mouse to select, the same on the timeline and in
// the animation editor.
inline QPen selectionRectPen()
{
	// darker than the fill, to stand out on the light grey of the tracks and on the graph
	QPen pen( QColor(200, 80, 0), 1, Qt::DashLine );
	// one pixel on screen, whatever the scale
	pen.setCosmetic( true );
	return pen;
}



inline QBrush selectionRectBrush()
{
	// clear enough over the tracks, which are light grey, and still showing the clips under it
	return QBrush( QColor(255, 140, 0, 140) );
}

#endif // SELECTIONRECT_H
