#ifndef UNDO_MUTE_H
#define UNDO_MUTE_H

#include "undo.h"
#include "timeline.h"

#include "engine/clip.h"



// The sound or the picture of clips, cut or given back; they are all in the other state.
class UndoClipMute : public QUndoCommand
{
public:
	UndoClipMute( Timeline *t, QList<Clip*> list, bool video, bool b ) : timeline( t ), clips( list ), isVideo( video ), mute( b ) {
		if ( video )
			setText( b ? QObject::tr("Mute picture") : QObject::tr("Unmute picture") );
		else
			setText( b ? QObject::tr("Mute sound") : QObject::tr("Unmute sound") );
	}

	void redo() { timeline->commandClipMute( clips, isVideo, mute ); }
	void undo() { timeline->commandClipMute( clips, isVideo, !mute ); }

private:
	Timeline *timeline;
	QList<Clip*> clips;
	bool isVideo, mute;
};



class UndoTrackMute : public QUndoCommand
{
public:
	UndoTrackMute( Timeline *t, int trackIndex, bool video, bool b ) : timeline( t ), track( trackIndex ), isVideo( video ), mute( b ) {
		if ( video )
			setText( b ? QObject::tr("Mute track picture") : QObject::tr("Unmute track picture") );
		else
			setText( b ? QObject::tr("Mute track sound") : QObject::tr("Unmute track sound") );
	}

	void redo() { timeline->commandTrackMute( track, isVideo, mute ); }
	void undo() { timeline->commandTrackMute( track, isVideo, !mute ); }

private:
	Timeline *timeline;
	int track;
	bool isVideo, mute;
};

#endif // UNDO_MUTE_H
