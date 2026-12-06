#ifndef SOURCE_H
#define SOURCE_H

#include "input/input.h"
#include "engine/flist.h"
#include "afx/audiofilter.h"

class Scene;



class Source
{
public:
	Source( QString path );
	Source( InputBase::InputType t, QString path, Profile prof, QString nameToDisplay = "" );
	
	void use();
	void release();
	
	const QString & getFileName() const;
	const QString & getDisplayName() const;
	qint64 getSize() const;
	const Profile & getProfile() const;
	// what the file says, getProfile() being what is used
	const Profile & getDetectedProfile() const { return detected; }
	// replaces the properties of the mask (Profile::Forced) with the given ones
	void setOverrides( int forced, const Profile &values );
	InputBase::InputType getType() const;
	// whether it lasts a given time, a file or a timeline: pictures and generators last as long as wanted
	bool isTimed() const { return getType() == InputBase::FFMPEG || getType() == InputBase::TIMELINE; }
	// The timeline of a source which is one, shown inside another (NULL for a file). It is the
	// project which holds it.
	Scene* getTimeline() const { return timeline; }
	void setTimeline( Scene *scene ) { timeline = scene; }
	// of a timeline, which are not those of a file
	void setDisplayName( const QString &name ) { displayName = name; }
	void setStreamDuration( double duration );
	// the properties of the timeline, which follow the project
	void setTimelineProfile( const Profile &p ) { profile = detected = p; }

	FList< QSharedPointer<GLFilter> > videoFilters;
	FList< QSharedPointer<AudioFilter> > audioFilters;
	
	void setAfter( InputBase::InputType t, Profile prof );

	// The part of the source to put on the timeline, chosen in the preview.
	// Times are in microseconds from the start of the stream, the out point
	// being the end of the last frame used.
	void setInPoint( double time );
	// an out point closer than tolerance to the end is the end
	void setOutPoint( double time, double tolerance );
	void clearInOutPoints() { inPoint = outPoint = 0; }
	bool isTrimmed() const { return inPoint > 0 || outPoint > 0; }
	double getInPoint() const { return inPoint; }
	double getOutPoint() const { return outPoint > 0 ? outPoint : profile.getStreamDuration(); }
	// what a new clip of this source starts at, and its length
	double getTrimStart() const { return profile.getStreamStartTime() + inPoint; }
	double getTrimLength() const { return getOutPoint() - inPoint; }

private:
	QString fileName;
	QString displayName;
	qint64 size;
	Profile profile;
	InputBase::InputType type;
	Profile detected, forcedValues;
	int forced;
	void applyOverrides();
	// 0 for the beginning and the end of the source
	double inPoint, outPoint;
	Scene *timeline;
	
	// HACK for glstabilize
	int refcount;
};
#endif //SOURCE_H
