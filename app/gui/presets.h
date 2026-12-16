#ifndef PRESETS_H
#define PRESETS_H

#include <QtXml>
#include <QImage>
#include <QList>
#include <QSharedPointer>
#include <QString>

#include "vfx/glfilter.h"



// A preset is a stack of effects saved with its settings: a banner, a title, a badge... It is put on a blank clip, which is how the
// titles are made, and the effects are those of the clip, so that everything can be changed afterwards. The ones of the application are
// in its resources, the ones of the user in a folder of theirs.
class Preset
{
public:
	enum Category { BANNERS, TITLES, BADGES, HIGHLIGHTS, CATEGORYCOUNT };

	Preset();

	// the file it is in
	QString key;
	// in English for the ones of the application, which are translated
	QString name;
	int category;
	// of the clip it is put on, in seconds
	double length;
	bool user;

	QString displayName() const;
	static QString categoryId( int category );
	static QString categoryName( int category );

	// new effects as saved, over the whole clip (positions in the units of the project)
	QList< QSharedPointer<GLFilter> > createFilters( double position, double clipLength ) const;
	// what the effects show once there, over a dark background and as large as it can be
	QImage thumbnail( int width, int height ) const;

	static QList<Preset> shipped();
	static QList<Preset> mine();
	static QList<Preset> all();
	// where the ones of the user are: it is made if it is not there
	static QString userDirectory();
	// the effects are saved in a new file, or in the one of the same name if "replace"; its key
	static QString save( const QString &name, int category, double length, const QList< QSharedPointer<GLFilter> > &filters, bool replace = false );
	// any file: what the files of the application are made with
	static bool write( const QString &file, const QString &name, int category, double length, const QList< QSharedPointer<GLFilter> > &filters );
	// the file of a preset of the user
	static bool remove( const Preset &preset );
	// whether the user has one of that name
	static bool exists( const QString &name );

private:
	QDomDocument doc;

	static Preset read( const QString &file, bool user );
	static QList<Preset> readDirectory( const QString &path, bool user );
};

#endif //PRESETS_H
