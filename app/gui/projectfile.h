#ifndef PROJECTFILE_H
#define PROJECTFILE_H

#include "xmlizer.h"
#include "engine/sampler.h"



class ProjectFile
{
public:
	ProjectFile() : readError( false ) {}

	bool loadProject( QString filename, QList<Source*> builtin );
	bool saveProject( QList<Source*> sources, Sampler *sampler, QString filename, QString backupProjectFilename = "" );
	// what saveProject writes
	QByteArray content( QList<Source*> sources, Sampler *sampler, QString backupProjectFilename = "" );

	QList<Source*> sourcesList;
	QList<Source*> builtinSources;
	QList<Scene*> sceneList;
	QString backupFilename;
	bool readError;
	
private:
	void readSource( QDomElement &element );
	void createScene( QDomElement &element );
	void readScene( QDomElement &element, Scene *scene );
	void readTrack( QDomElement &element, Scene *scene, int index );
	void readClip( QDomElement &element, Scene *scene, int trackIndex );
	void readTransition( QDomElement &element, Clip *clip );
	void breakTimelineCycles();
	
	void writeSource( QDomNode &parent, Source *source );
	void writeTracks( QDomNode &parent, Sampler *sampler );

	QDomDocument document;
	Profile projectProfile;
};

#endif //PROJECTFILE_H
