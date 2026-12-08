#ifndef PROJECTFILE_H
#define PROJECTFILE_H

#include "xmlizer.h"
#include "engine/sampler.h"



// the shapes of pixel which a project file is read with: its loading refuses the others
const double MINPROJECTSAR = 0.3;
const double MAXPROJECTSAR = 2.0;



class ProjectFile
{
public:
	ProjectFile() : readError( false ) {}

	bool loadProject( QString filename, QList<Source*> builtin );
	// lets the window live during a long loading, without taking what the user does
	static void pumpUiEvents();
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
