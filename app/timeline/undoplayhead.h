#ifndef UNDO_PLAYHEAD_H
#define UNDO_PLAYHEAD_H

#include "undo.h"
#include "timeline.h"



// A move of the playhead which is part of an edit, undone with it.
class UndoPlayhead : public QUndoCommand
{
public:
	UndoPlayhead(Timeline *t, double from, double to) {
		timeline = t;
		oldPosition = from;
		newPosition = to;
	}

	void redo() {
		timeline->commandPlayhead(newPosition);
	}

	void undo() {
		timeline->commandPlayhead(oldPosition);
	}

private:
	Timeline *timeline;
	double oldPosition, newPosition;
};

#endif // UNDO_PLAYHEAD_H
