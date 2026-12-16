#ifndef PRESETS_H
#define PRESETS_H

#include <QtXml>
#include <QImage>
#include <QList>
#include <QSharedPointer>
#include <QString>

#include "vfx/glfilter.h"



// A compound effect (a preset) is a stack of effects saved with its settings: a banner, a title, a badge, a background, the grading of a
// video... It is made on a base: a blank clip, which is how the titles are made, a pattern for a background, or nothing for the effects
// of a video. Dropped where there is no clip, it makes a clip of its base, and it can not be if it has none; dropped on a clip, it adds
// its effects to it. The effects are those of the clip, so that everything can be changed afterwards. The ones of the application are
// in its resources, the ones of the user in a folder of theirs.
class Preset
{
public:
	enum Category { BANNERS, TITLES, BADGES, HIGHLIGHTS, BACKGROUNDS, EFFECTS, CATEGORYCOUNT };
	// the file name of the blank source, the base of the titles and of the files saved before there were others
	static QString blankBase() { return "GLSL_Blank"; }

	Preset();

	// the file it is in
	QString key;
	// in English for the ones of the application, which are translated
	QString name;
	int category;
	// of the clip it is put on, in seconds
	double length;
	bool user;
	// the file name of the source of the clip it makes (blankBase() or the one of a pattern), empty if it has none
	QString base;

	// can only be put on a clip which is there
	bool needsClip() const { return base.isEmpty(); }
	QString displayName() const;
	static QString categoryId( int category );
	static QString categoryName( int category );

	// new effects as saved, over the whole clip (positions in the units of the project). "keepTiming": as they were put on the clip it was made
	// of, the ones which began later or ended sooner keep their share of the clip, and the ones which stay at its start or at its end (the
	// fades) keep their own length, as when effects are put on a clip one by one
	QList< QSharedPointer<GLFilter> > createFilters( double position, double clipLength, bool keepTiming = false ) const;
	// what the effects show once there, over a dark background (or the picture given) and as large as it can be
	QImage thumbnail( int width, int height, const QImage &background = QImage() ) const;

	static QList<Preset> shipped();
	static QList<Preset> mine();
	static QList<Preset> all();
	// where the ones of the user are: it is made if it is not there
	static QString userDirectory();
	// the effects are saved in a new file, or in the one of the same name if "replace"; its key
	static QString save( const QString &name, int category, double length, const QList< QSharedPointer<GLFilter> > &filters, bool replace = false,
		const QString &base = blankBase() );
	// any file: what the files of the application are made with
	static bool write( const QString &file, const QString &name, int category, double length, const QList< QSharedPointer<GLFilter> > &filters,
		const QString &base = blankBase() );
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
