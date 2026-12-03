#ifndef UNDO_EFFECT_ANIM_H
#define UNDO_EFFECT_ANIM_H

#include "undo.h"
#include "timeline.h"

#include "engine/clip.h"



// Change of the animation graphs of one or several parameters of an effect, stored as the complete key lists before and after.
class UndoEffectAnim : public QUndoCommand
{
public:
	UndoEffectAnim(Timeline *t, QSharedPointer<Filter> f, const QList<AnimationChange> &c, bool canMerge) {
		timeline = t;
		filter = f;
		changes = c;
		// only the continuous changes of a value are merged
		mergeable = canMerge;
		if (changes.count() == 1)
			setText(QObject::tr("%1 animation").arg(changes[0].param->name));
		else
			setText(QObject::tr("Animation"));
		firstRedo = true;
	}

	void redo() {
		if (firstRedo) {
			firstRedo = false;
		}
		else {
			timeline->commandEffectAnim(filter, changes, true);
		}
	}

	void undo() {
		timeline->commandEffectAnim(filter, changes, false);
	}

	int id() const {
		return mergeable ? UNDO_EFFECT_ANIM : -1;
	}

	bool mergeWith(const QUndoCommand *other) {
		if (!mergeable || other->id() != id())
			return false;
		const UndoEffectAnim *o = static_cast<const UndoEffectAnim*>(other);
		if (o->filter != filter || o->changes.count() != changes.count())
			return false;
		for (int i = 0; i < changes.count(); ++i) {
			if (o->changes[i].param != changes[i].param)
				return false;
		}

		for (int i = 0; i < changes.count(); ++i)
			changes[i].newKeys = o->changes[i].newKeys;
		return true;
	}

private:
	Timeline *timeline;
	QSharedPointer<Filter> filter;
	QList<AnimationChange> changes;
	bool mergeable, firstRedo;
};

#endif // UNDO_EFFECT_ANIM_H
