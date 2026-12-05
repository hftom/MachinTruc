#ifndef UNDO_EFFECT_BYPASS_H
#define UNDO_EFFECT_BYPASS_H

#include "undo.h"
#include "timeline.h"

#include "engine/clip.h"



class UndoEffectBypass : public QUndoCommand
{
public:
	// the effects of a clip to disable, or to enable; they are all in the other state
	UndoEffectBypass(Timeline *t, Clip *c, QList< QSharedPointer<Filter> > list, bool b) {
		timeline = t;
		clip = c;
		filters = list;
		bypass = b;
		setText(b ? QObject::tr("Disable effect") : QObject::tr("Enable effect"));
	}
	
	void redo() {
		timeline->commandEffectBypass(clip, filters, bypass);
	}
	
	void undo() {
		timeline->commandEffectBypass(clip, filters, !bypass);
	}
	
private:
	Timeline *timeline;
	Clip *clip;
	QList< QSharedPointer<Filter> > filters;
	bool bypass;
};

#endif // UNDO_EFFECT_BYPASS_H
