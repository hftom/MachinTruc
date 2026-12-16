#ifndef GLFILTER_H
#define GLFILTER_H

#define GL_GLEXT_PROTOTYPES

#include <QPainter>
#include <QRect>

#include <movit/effect.h>
#include <movit/effect_util.h>

#include "engine/filter.h"
#include "engine/frame.h"

using namespace movit;



class GLFilter : public Filter
{
public:
	GLFilter( QString id, QString name ) : Filter( id, name ) {}
	virtual ~GLFilter() {}

	// single input effects
	virtual bool process( const QList<Effect*>&, double /*pts*/, Frame*, Profile* ) { return true; }
	// 2 inputs effects (transitions)
	virtual bool process( const QList<Effect*>&, double /*pts*/, Frame* /*first*/, Frame* /*second*/, Profile* ) { return true; }

	virtual QList<Effect*> getMovitEffects() = 0;
	// What an object put over the picture shows at "pts", painted on the picture of the given size for a preview; "drawn" is where. False for
	// the effects which are not such objects.
	virtual bool paintPreview( QPainter &, double /*pts*/, int /*width*/, int /*height*/, QRect &/*drawn*/ ) { return false; }
	virtual QList<Effect*> getMovitEffectsFirst() { QList<Effect*> list; return list; }
	virtual QList<Effect*> getMovitEffectsSecond() { QList<Effect*> list; return list; }
	// The effects of the chain for each picture of a transition, before it is processed: the chain is shared by all the filters
	// which have its description, and was built with the effects of one of them.
	virtual void useMovitEffects( const QList<Effect*>& /*first*/, const QList<Effect*>& /*second*/ ) {}

	virtual QString getDescriptor( double, Frame*, Profile* ) { return getIdentifier(); }
	virtual QString getDescriptorFirst( double, Frame*, Profile* ) { return ""; }
	virtual QString getDescriptorSecond( double, Frame*, Profile* ) { return ""; }

	static std::string getShader(QString name);
	static QString getQStringShader(QString name);
};

#endif //GLFILTER_H
