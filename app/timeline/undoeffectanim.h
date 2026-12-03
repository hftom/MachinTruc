#ifndef UNDO_EFFECT_ANIM_H
#define UNDO_EFFECT_ANIM_H

#include "undo.h"
#include "timeline.h"

#include "engine/clip.h"



// Change of the animation graph of a parameter, stored as the complete list of keys before and after.
class UndoEffectAnim : public QUndoCommand
{
public:
	UndoEffectAnim(Timeline *t, QSharedPointer<Filter> f, Parameter *p, const QList<AnimationKey> &oldK, const QList<AnimationKey> &newK, bool canMerge) {
		timeline = t;
		filter = f;
		param = p;
		oldKeys = oldK;
		newKeys = newK;
		mergeable = canMerge;
		setText(QObject::tr("%1 animation").arg(param->name));
		firstRedo = true;
	}

	void redo() {
		if (firstRedo) {
			firstRedo = false;
		}
		else {
			timeline->commandEffectAnim(filter, param, newKeys);
		}
	}

	void undo() {
		timeline->commandEffectAnim(filter, param, oldKeys);
	}

	// only the continuous changes of a value (slider, overlay) are merged
	int id() const {
		return mergeable ? UNDO_EFFECT_ANIM : -1;
	}

	bool mergeWith(const QUndoCommand *other) {
		if (!mergeable || other->id() != id())
			return false;
		const UndoEffectAnim *o = static_cast<const UndoEffectAnim*>(other);
		if (o->filter != filter || o->param != param)
			return false;

		newKeys = o->newKeys;
		return true;
	}

private:
	Timeline *timeline;
	QSharedPointer<Filter> filter;
	Parameter *param;
	QList<AnimationKey> oldKeys, newKeys;
	bool mergeable, firstRedo;
};

#endif // UNDO_EFFECT_ANIM_H
