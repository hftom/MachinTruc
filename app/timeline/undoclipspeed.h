#ifndef UNDO_CLIP_SPEED_H
#define UNDO_CLIP_SPEED_H

#include "undo.h"
#include "timeline.h"

#include "engine/clip.h"



class UndoClipSpeed : public QUndoCommand
{
public:
	UndoClipSpeed(Timeline *t, Clip *c, int track, double oldLen, double newLen, Transition *oldTail, Transition *newTail, bool alreadySet, const ClipState &oldClip, const ClipState &newClip) {
		clip = c;
		timeline = t;
		oldTailTransition = oldTail ? new Transition(oldTail) : NULL;
		newTailTransition = newTail ? new Transition(newTail) : NULL;
		trackNumber = track;
		oldLength = oldLen;
		newLength = newLen;
		firstRedo = alreadySet;
		oldState = oldClip;
		newState = newClip;
		setText(QObject::tr("Clip speed"));
	}
	
	~UndoClipSpeed() {
		if (oldTailTransition) delete oldTailTransition;
		if (newTailTransition) delete newTailTransition;;
	}
	
	void redo() {
		if (firstRedo) {
			firstRedo = false;
		}
		else {
			timeline->commandClipSpeed(clip, trackNumber, newState, newLength, newTailTransition);
		}
	}
	
	void undo() {
		timeline->commandClipSpeed(clip, trackNumber, oldState, oldLength, oldTailTransition);
	}
	
private:
	bool firstRedo;
	int trackNumber;
	double oldLength, newLength;
	Clip *clip;
	Timeline *timeline;
	Transition *oldTailTransition, *newTailTransition;
	ClipState oldState, newState;
};

#endif // UNDO_CLIP_SPEED_H
