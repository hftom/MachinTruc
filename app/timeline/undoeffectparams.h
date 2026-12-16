#ifndef UNDO_EFFECT_PARAMS_H
#define UNDO_EFFECT_PARAMS_H

#include "undo.h"
#include "timeline.h"



// The same setting changed on several effects or transitions at once, as when a transition is set for a selection of clips:
// one step of the history, and the moves of a slider make one step.
class UndoEffectParams : public QUndoCommand
{
public:
	struct Change {
		QSharedPointer<Filter> filter;
		Parameter *param;
		QVariant oldValue, newValue;
	};

	UndoEffectParams(Timeline *t, const QList<Change> &list) : timeline( t ), changes( list ), firstRedo( true ), mergeable( true ) {
		setText(QObject::tr("%1 value, %n clip(s)", "", changes.count()).arg(changes.first().param->name));
	}

	// several settings of one effect changed together by a handle on the picture: each drag is a step of its own
	UndoEffectParams(Timeline *t, const QList<Change> &list, const QString &text) : timeline( t ), changes( list ), firstRedo( true ), mergeable( false ) {
		setText( text );
	}

	void redo() {
		// the values are set already when the command is made
		if (firstRedo) {
			firstRedo = false;
			return;
		}
		for ( int i = 0; i < changes.count(); ++i )
			timeline->commandEffectParam(changes[i].filter, changes[i].param, changes[i].newValue);
	}

	void undo() {
		for ( int i = 0; i < changes.count(); ++i )
			timeline->commandEffectParam(changes[i].filter, changes[i].param, changes[i].oldValue);
	}

	int id() const {
		return mergeable ? UNDO_EFFECT_PARAMS : -1;
	}

	bool mergeWith(const QUndoCommand *other) {
		if ( other->id() != id() )
			return false;
		const UndoEffectParams *o = static_cast<const UndoEffectParams*>( other );
		if ( o->changes.count() != changes.count() )
			return false;
		for ( int i = 0; i < changes.count(); ++i ) {
			if ( o->changes[i].filter.data() != changes[i].filter.data() || o->changes[i].param != changes[i].param )
				return false;
		}
		for ( int i = 0; i < changes.count(); ++i )
			changes[i].newValue = o->changes[i].newValue;
		return true;
	}

private:
	Timeline *timeline;
	QList<Change> changes;
	bool firstRedo, mergeable;
};

#endif // UNDO_EFFECT_PARAMS_H
