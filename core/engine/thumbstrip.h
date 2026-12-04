#ifndef THUMBSTRIP_H
#define THUMBSTRIP_H

#include <vector>

#include <QByteArray>
#include <QCache>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QSet>
#include <QSharedPointer>
#include <QString>
#include <QThreadPool>



// Small images of a video file, about one per second, taken on key frames.
class ThumbStrip
{
public:
	ThumbStrip() : complete( false ), fileSize( 0 ), fileTime( 0 ), images( 400 ) {}

	// index of the image closest to a time of the file (microseconds), -1 if empty
	int indexAt( double time ) const;
	// decompressed on demand. Interface thread only.
	QImage image( int index ) const;

	bool save( const QString &cacheFile, const QString &path ) const;
	bool load( const QString &cacheFile, const QString &path );

	bool complete;
	qint64 fileSize, fileTime;  // to detect that the file has changed
	std::vector<double> times;
	std::vector<QByteArray> jpegs;

private:
	mutable QCache<int, QImage> images;
};



// Strips are made once in the background and kept on disk, so that all
// projects share them. Thread safe.
class ThumbStripCache
{
public:
	enum { HEIGHT = 80 };

	static ThumbStripCache* instance();

	// Returns what is known about the file, starting to read it if needed:
	// null if nothing yet, partial while it is being read, empty without video.
	QSharedPointer<const ThumbStrip> get( const QString &path );
	bool isPending( const QString &path );

	// for tests, the default is ~/MachinTruc/strip
	void setDirectory( const QString &dir ) { directory = dir; }
	QString cacheFile( const QString &path ) const;

private:
	ThumbStripCache();
	void run( const QString &path );
	void publish( const QString &path, const ThumbStrip &strip );
	friend class ThumbStripTask;

	QMutex mutex;
	QHash< QString, QSharedPointer<ThumbStrip> > results;
	QSet<QString> pending;
	QThreadPool pool;
	QString directory;
};

#endif // THUMBSTRIP_H
