#ifndef UNDO_ROLL_H
#define UNDO_ROLL_H

#include "undo.h"
#include "timeline.h"

#include "engine/clip.h"



// the cut between two neighbour clips
class UndoRoll : public QUndoCommand
{
public:
	UndoRoll(Timeline *t, Clip *a, Clip *b, int track, double move) {
		timeline = t;
		left = a;
		right = b;
		trackNumber = track;
		delta = move;
		setText(QObject::tr("Roll"));
	}

	void redo() {
		timeline->commandRoll(left, right, trackNumber, delta);
	}

	void undo() {
		timeline->commandRoll(left, right, trackNumber, -delta);
	}

private:
	Timeline *timeline;
	Clip *left, *right;
	int trackNumber;
	double delta;
};



// the part of the file a clip shows
class UndoSlip : public QUndoCommand
{
public:
	UndoSlip(Timeline *t, Clip *c, int track, double from, double to) {
		timeline = t;
		clip = c;
		trackNumber = track;
		oldStart = from;
		newStart = to;
		setText(QObject::tr("Slip"));
	}

	void redo() {
		timeline->commandSlip(clip, trackNumber, newStart);
	}

	void undo() {
		timeline->commandSlip(clip, trackNumber, oldStart);
	}

private:
	Timeline *timeline;
	Clip *clip;
	int trackNumber;
	double oldStart, newStart;
};

#endif // UNDO_ROLL_H
