#include <QFileInfo>

#include "engine/source.h"



Source::Source( InputBase::InputType t, QString path, Profile prof, QString nameToDisplay ) 
	: fileName( path ),
	displayName(nameToDisplay),
	profile( prof ),
	type( t ),
	detected( prof ),
	forced( 0 ),
	inPoint( 0 ),
	outPoint( 0 ),
	timeline( NULL ),
	refcount( 1 )
{
	size = QFileInfo( path ).size();
}



Source::Source( QString path )
	: fileName( path ),
	type( InputBase::UNDEF ),
	forced( 0 ),
	inPoint( 0 ),
	outPoint( 0 ),
	timeline( NULL ),
	refcount( 1 )
{
	size = QFileInfo( path ).size();
}



void Source::setStreamDuration( double duration )
{
	profile.setStreamDuration( duration );
	detected.setStreamDuration( duration );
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
	detected = prof;
	type = t;
	applyOverrides();
}



void Source::setOverrides( int mask, const Profile &values )
{
	forced = mask;
	forcedValues = values;
	applyOverrides();
}



void Source::applyOverrides()
{
	profile = detected;
	profile.setVideoForced( forced );
	if ( forced & Profile::FORCE_SAR )
		profile.setVideoSAR( forcedValues.getVideoSAR() );
	if ( forced & Profile::FORCE_INTERLACE ) {
		profile.setVideoInterlaced( forcedValues.getVideoInterlaced() );
		profile.setVideoTopFieldFirst( forcedValues.getVideoTopFieldFirst() );
	}
	if ( forced & Profile::FORCE_COLORSPACE )
		profile.setVideoColorSpace( forcedValues.getVideoColorSpace() );
	if ( forced & Profile::FORCE_PRIMARIES )
		profile.setVideoColorPrimaries( forcedValues.getVideoColorPrimaries() );
	if ( forced & Profile::FORCE_GAMMA )
		profile.setVideoGammaCurve( forcedValues.getVideoGammaCurve() );
	if ( forced & Profile::FORCE_RANGE )
		profile.setVideoColorFullRange( forcedValues.getVideoColorFullRange() );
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
