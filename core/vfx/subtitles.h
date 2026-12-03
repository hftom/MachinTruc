#ifndef SUBTITLES_H
#define SUBTITLES_H

#include <QSharedPointer>
#include <QString>
#include <QVector>



// The content of a SubRip (.srt) file.
class Subtitles
{
public:
	struct Entry {
		double start, end;  // seconds
		QString text;       // lines separated by '\n', without markup
	};

	// null if the file can not be read or holds no subtitle
	static QSharedPointer<const Subtitles> load( const QString &path );
	static bool parse( const QString &content, QVector<Entry> &entries );

	// index of the subtitle shown at a time, -1 if none
	int indexAt( double time ) const;

	QVector<Entry> entries;  // sorted by start time
};

#endif //SUBTITLES_H
