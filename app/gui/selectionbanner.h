#ifndef SELECTIONBANNER_H
#define SELECTIONBANNER_H

#include <QLabel>

// A band which cannot be missed, to say that what is set in a page is set on several clips: the transitions or the effects of
// the clips selected.
inline QLabel* newSelectionBanner()
{
	QLabel *label = new QLabel();
	label->setWordWrap( true );
	label->setStyleSheet( "QLabel { background-color: rgba(232, 163, 23, 55); border: 1px solid #e8a317; border-left: 5px solid #e8a317;"
		" border-radius: 3px; padding: 7px 9px; font-weight: bold; }" );
	label->setMargin( 2 );
	label->setHidden( true );
	return label;
}

#endif // SELECTIONBANNER_H
