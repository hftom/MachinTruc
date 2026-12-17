#include "version.h"

#ifndef MACHINTRUC_VERSION
#define MACHINTRUC_VERSION "unknown"
#endif

QString machintrucVersion()
{
	return QString::fromLatin1( MACHINTRUC_VERSION );
}
