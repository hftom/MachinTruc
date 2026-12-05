#include "glchecker.h"



GLChecker::GLChecker( QString id, QString name ) : GLFilter( id, name )
{
}



QList<Effect*> GLChecker::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new CheckerEffect() );

	return list;
}
