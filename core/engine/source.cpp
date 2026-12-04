#include <QFileInfo>

#include "engine/source.h"



Source::Source( InputBase::InputType t, QString path, Profile prof, QString nameToDisplay ) 
	: fileName( path ),
	displayName(nameToDisplay),
	profile( prof ),
	type( t ),
	inPoint( 0 ),
	outPoint( 0 ),
	refcount( 1 )
{
	size = QFileInfo( path ).size();
}



Source::Source( QString path )
	: fileName( path ),
	type( InputBase::UNDEF ),
	inPoint( 0 ),
	outPoint( 0 ),
	refcount( 1 )
{
	size = QFileInfo( path ).size();
}



void Source::use()
{
	++refcount;
}



void Source::release()
{
	if (--refcount)
		return;
	delete this;
}



void Source::setAfter( InputBase::InputType t, Profile prof )
{
	profile = prof;
	type = t;
}



void Source::setInPoint( double time )
{
	if ( time < 0 || time >= profile.getStreamDuration() )
		return;
	inPoint = time;
	// an in point after the out point starts a new selection
	if ( outPoint > 0 && outPoint <= inPoint )
		outPoint = 0;
}



void Source::setOutPoint( double time, double tolerance )
{
	if ( time <= 0 )
		return;
	outPoint = time < profile.getStreamDuration() - tolerance ? time : 0;
	if ( outPoint > 0 && outPoint <= inPoint )
		inPoint = 0;
}



const QString & Source::getFileName() const
{
	return fileName;
}



const QString & Source::getDisplayName() const
{
	return displayName.isEmpty() ? fileName : displayName;
}



qint64 Source::getSize() const
{
	return size;
}



const Profile & Source::getProfile() const
{
	return profile;
}



InputBase::InputType Source::getType() const
{
	return type;
}
