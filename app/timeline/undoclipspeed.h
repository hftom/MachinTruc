#ifndef UNDO_CLIP_SPEED_H
#define UNDO_CLIP_SPEED_H

#include "undo.h"
#include "timeline.h"

#include "engine/clip.h"



class UndoClipSpeed : public QUndoCommand
{
public:
	UndoClipSpeed(Timeline *t, Clip *c, int track, double oldSpeed, double newSpeed, double oldLen, double newLen, Transition *oldTail, Transition *newTail, bool alreadySet, const ClipState &oldClip, const ClipState &newClip) {
		clip = c;
		timeline = t;
		oldTailTransition = oldTail ? new Transition(oldTail) : NULL;
		newTailTransition = newTail ? new Transition(newTail) : NULL;
		trackNumber = track;
		oldClipSpeed = oldSpeed;
		newClipSpeed = newSpeed;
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
			timeline->commandClipSpeed(clip, trackNumber, newClipSpeed, newLength, newTailTransition);
			timeline->restoreClipState(clip, trackNumber, newState);
		}
	}
	
	void undo() {
		timeline->commandClipSpeed(clip, trackNumber, oldClipSpeed, oldLength, oldTailTransition);
		timeline->restoreClipState(clip, trackNumber, oldState);
	}
	
private:
	bool firstRedo;
	int trackNumber;
	double oldClipSpeed, newClipSpeed;
	double oldLength, newLength;
	Clip *clip;
	Timeline *timeline;
	Transition *oldTailTransition, *newTailTransition;
	ClipState oldState, newState;
};

#endif // UNDO_CLIP_SPEED_H
