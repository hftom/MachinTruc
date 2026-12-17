#ifndef STABILIZECOLLECTION_H
#define STABILIZECOLLECTION_H

#include <QThread>
#include <QVector>
#include <QDir>
#include <QList>
#include <QMutex>
#include <QMutexLocker>
#include <QTimer>
#include <QDateTime>

#include "source.h"



class StabilizeTransform
{
public:
	enum Status{ STABERROR, STABENQUEUED, STABINPROGRESS, STABREADY };

	StabilizeTransform( double aPts, float aX, float aY, float anAlpha, float aZoom )
		: pts(aPts), x(aX), y(aY), alpha(anAlpha), zoom(aZoom)
	{}

	double pts;
	float x;
	float y;
	float alpha;
	float zoom;
};



// What the analysis of a source finds: the motion of the camera between each frame and the
// previous one, which does not depend on the way it is smoothed afterwards
class StabilizeRaw
{
public:
	StabilizeRaw() : width( 0 ), height( 0 ) {}
	int count() const { return pts.count(); }

	int width, height;
	QVector<double> pts;
	QVector<float> x, y, alpha;
};



class StabMotionDetect : public QThread
{
public:
	StabMotionDetect( Source *aSource );
	~StabMotionDetect();
	void go();
	void stop();
	// gives the ownership to the caller
	StabilizeRaw* getRawOwnership();
	bool getFinishedSuccess() { return finishedSuccess; }
	bool getStarted() { return started; }
	int getProgress() { return progress; }
	QString getFileName() { return fileName; }
	void setLastQuery() { lastQuery = QDateTime::currentDateTime(); }
	bool isOutDatedQuery() { return lastQuery.secsTo(QDateTime::currentDateTime()) > 10; }
	
protected:
	void run();
	
private:
	int progress;
	bool started;
	bool finishedSuccess;
	bool running;
	// the analysis keeps its source, which the project may let go while it waits or runs
	Source *source;
	QString fileName;
	StabilizeRaw *raw;
	QDateTime lastQuery;
};



class StabilizeItem
{
public:
	StabilizeItem( QString fileName, StabilizeRaw *aRaw )
		: sourceName( fileName ),
		raw( aRaw ), // NULL if detection error
		refcount(0)
	{}
	~StabilizeItem() {
		delete raw;
	}
	
	QString getSourceName() const { return sourceName; }
	StabilizeRaw* getRaw() { return raw; }
	void use() { ++refcount; }
	bool release() { return --refcount == 0; }
	
private:
	QString sourceName;
	StabilizeRaw *raw;
	int refcount;
};



class StabilizeCollection : public QObject
{
	Q_OBJECT
public:
	static StabilizeCollection* getGlobalInstance();
	
	StabilizeRaw* getRaw( Source *source, int &status, int &progress );
	void releaseRaw( StabilizeRaw *raw );
	// The transforms to apply for a camera path smoothed over about halfWindow seconds on each
	// side, with the zoom needed to hide the borders.
	static QList<StabilizeTransform> smooth( const StabilizeRaw &raw, double halfWindow );
	static bool saveRaw( const QString &path, const StabilizeRaw &raw );
	static bool loadRaw( const QString &path, StabilizeRaw &raw );
	bool hasTransforms( QString fileName );
	bool hasRunningJobs() { QMutexLocker ml( &lock ); return stabDetect.count() > 0; }
	static bool cdStabilizeDir( QDir &dir );
	static QString pathToFileName( QString path );
	
private slots:
	void checkDetectionThreads();
	
private:
	StabilizeCollection();
	StabilizeCollection( const StabilizeCollection& ) : QObject() {}

	// the lists and the counts of use: asked for from the interface and from the threads which compose, which let go the last use
	QMutex lock{ QMutex::Recursive };
	QTimer checkDetectionTimer;
	QList<StabilizeItem*> stabItems;
	QList<StabMotionDetect*> stabDetect;
	static StabilizeCollection globalInstance;
};

#endif // STABILIZECOLLECTION_H
