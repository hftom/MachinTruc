#ifndef TESTUTIL_H
#define TESTUTIL_H

#include <QVariant>

#include "engine/filter.h"



static inline Parameter* param( Filter &f, const QString &id )
{
	foreach ( Parameter *p, f.getParameters() ) {
		if ( p->id == id )
			return p;
	}
	qFatal( "%s has no parameter %s", qPrintable( f.getIdentifier() ), qPrintable( id ) );
	return NULL;
}



static inline void set( Filter &f, const QString &id, const QVariant &value )
{
	param( f, id )->value = value;
}

#endif // TESTUTIL_H
