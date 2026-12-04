#ifndef CLIPBOARD_H
#define CLIPBOARD_H

#include <QAction>

#include "timeline/clipviewitem.h"
#include "xmlizer.h"



class ClipBoard : public QObject
{
	Q_OBJECT
public:
	ClipBoard(QAction *copy, QAction *cut, QAction *paste);

	QString getCopyType();
	
	void copyClips( QList< QList<Clip*>* > *list );
	QList< QList<Clip*>* >* getClips( QList<Source*> sourcesList, QList<Source*> builtin, Scene *scene );
	void deleteClips(QList< QList<Clip*>* > *list);
	
	
	void copyFilters(QList< QSharedPointer<Filter> > filters, bool audio);
	// new instances of the copied effects, in the same order
	QList< QSharedPointer<Filter> > getFilters();
	
public slots:
	void clipSelected(ClipViewItem*);
	void reset();

private:
	void readTrack( QDomElement &element, QList<Clip*> *track, QList<Source*> *sourcesList, QList<Source*> *builtin, Scene *scene );
	
	QDomDocument document;
	
	QAction *actionCopy, *actionCut, *actionPaste;
};

#endif // CLIPBOARD_H
