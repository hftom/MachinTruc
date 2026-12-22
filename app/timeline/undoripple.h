#ifndef UNDO_RIPPLE_H
#define UNDO_RIPPLE_H

#include "undo.h"
#include "timeline.h"

#include "engine/clip.h"



// The clips which follow a deleted or trimmed one, and the trim itself.
class UndoRipple : public QUndoCommand
{
public:
	// clip is NULL when nothing is trimmed
	UndoRipple(Timeline *t, Clip *c, int track, bool start, double oldLen, double newLen,
			const QList<Clip*> &followers, const QList<int> &followerTracks, double move) {
		timeline = t;
		clip = c;
		trackNumber = track;
		atStart = start;
		oldLength = oldLen;
		newLength = newLen;
		clips = followers;
		trackNumbers = followerTracks;
		delta = move;
		haveNewState = false;
		if ( c )
			oldState = c->state();
		setText(c ? QObject::tr("Trim clip") : QObject::tr("Close the gap"));
	}

	void redo() {
		timeline->commandRipple(clip, trackNumber, atStart, newLength, clips, trackNumbers, delta);
		if ( clip ) {
			// what the trim made of the clip is known once it is done
			if ( !haveNewState ) {
				newState = clip->state();
				haveNewState = true;
			}
			else
				timeline->restoreClipState(clip, trackNumber, newState);
		}
	}

	void undo() {
		timeline->commandRipple(clip, trackNumber, atStart, oldLength, clips, trackNumbers, -delta);
		if ( clip )
			timeline->restoreClipState(clip, trackNumber, oldState);
	}

private:
	Timeline *timeline;
	Clip *clip;
	bool atStart;
	int trackNumber;
	double oldLength, newLength, delta;
	QList<Clip*> clips;
	QList<int> trackNumbers;
	ClipState oldState, newState;
	bool haveNewState;
};

#endif // UNDO_RIPPLE_H
