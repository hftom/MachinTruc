#include <QRegularExpression>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>

#include "engine/util.h"
#include "gui/presets.h"
#include "gui/xmlizer.h"



namespace {

const char *CATEGORYIDS[] = { "banners", "titles", "badges", "highlights", "backgrounds", "effects" };

// in the file, for a preset which has no base
const char *NOBASE = "none";

const char *EXTENSION = ".mtpreset";

// the length of a clip is saved to a tenth of a second: what is that near to the start or the end of it is at it
const double TIMETOLERANCE = 0.06 * MICROSECOND;

}



Preset::Preset() : category( TITLES ), length( 5.0 ), user( false ), base( blankBase() )
{
}



QString Preset::displayName() const
{
	// the names of the presets of the application, which are in English in their files: listed for the translations
	static const char *names[] = { QT_TRANSLATE_NOOP( "Preset", "Lower third" ), QT_TRANSLATE_NOOP( "Preset", "Name label" ), QT_TRANSLATE_NOOP( "Preset", "Typewriter" ),
		QT_TRANSLATE_NOOP( "Preset", "Flying letters" ), QT_TRANSLATE_NOOP( "Preset", "Round badge" ), QT_TRANSLATE_NOOP( "Preset", "Speech bubble" ),
		QT_TRANSLATE_NOOP( "Preset", "Frame" ), QT_TRANSLATE_NOOP( "Preset", "Circle" ), QT_TRANSLATE_NOOP( "Preset", "Arrow" ),
		QT_TRANSLATE_NOOP( "Preset", "Name with accent bar" ), QT_TRANSLATE_NOOP( "Preset", "Name in boxes" ), QT_TRANSLATE_NOOP( "Preset", "Underlined name" ),
		QT_TRANSLATE_NOOP( "Preset", "Centered title" ), QT_TRANSLATE_NOOP( "Preset", "Decoding" ), QT_TRANSLATE_NOOP( "Preset", "Drawn outline" ),
		QT_TRANSLATE_NOOP( "Preset", "Bouncing letters" ), QT_TRANSLATE_NOOP( "Preset", "Scrolling ticker" ), QT_TRANSLATE_NOOP( "Preset", "Counter" ),
		QT_TRANSLATE_NOOP( "Preset", "Rolling credits" ), QT_TRANSLATE_NOOP( "Preset", "Subtitles" ) };
	Q_UNUSED( names );
	return user ? name : QCoreApplication::translate( "Preset", name.toUtf8().constData() );
}



QString Preset::categoryId( int category )
{
	return category >= 0 && category < CATEGORYCOUNT ? CATEGORYIDS[category] : CATEGORYIDS[TITLES];
}



QString Preset::categoryName( int category )
{
	const char *names[] = { QT_TRANSLATE_NOOP( "Preset", "Banners" ), QT_TRANSLATE_NOOP( "Preset", "Animated titles" ),
		QT_TRANSLATE_NOOP( "Preset", "Badges" ), QT_TRANSLATE_NOOP( "Preset", "Highlights" ), QT_TRANSLATE_NOOP( "Preset", "Backgrounds" ),
		QT_TRANSLATE_NOOP( "Preset", "Effects" ) };
	return category >= 0 && category < CATEGORYCOUNT ? QCoreApplication::translate( "Preset", names[category] ) : QString();
}



// The texts of the presets of the application are in English in their files, and are translated, as the names are.
static void translateText( const QSharedPointer<Filter> &f )
{
	// the placeholder texts, listed for the translations
	static const char *texts[] = { QT_TRANSLATE_NOOP( "Preset", "Your name\nYour title" ), QT_TRANSLATE_NOOP( "Preset", "Your name" ),
		QT_TRANSLATE_NOOP( "Preset", "Hello!" ), QT_TRANSLATE_NOOP( "Preset", "NEW" ), QT_TRANSLATE_NOOP( "Preset", "First Last" ),
		QT_TRANSLATE_NOOP( "Preset", "Position" ), QT_TRANSLATE_NOOP( "Preset", "TITLE" ), QT_TRANSLATE_NOOP( "Preset", "Subtitle" ),
		QT_TRANSLATE_NOOP( "Preset", "NEWS" ), QT_TRANSLATE_NOOP( "Preset", "Views" ),
		QT_TRANSLATE_NOOP( "Preset", "The text of the ticker goes by from the right to the left of the picture" ) };
	Q_UNUSED( texts );
	foreach ( Parameter *p, f->getParameters() ) {
		if ( p->id == "text" )
			p->value = QCoreApplication::translate( "Preset", p->value.toString().toUtf8().constData() );
		// the file holds the text a new effect has: it is translated with it
		else if ( p->id == "credits" )
			p->value = QCoreApplication::translate( "TitleSpec", p->value.toString().toUtf8().constData() );
	}
}



QList< QSharedPointer<GLFilter> > Preset::createFilters( double position, double clipLength, bool keepTiming ) const
{
	QList< QSharedPointer<GLFilter> > list;
	QDomElement root = doc.documentElement();
	for ( QDomElement e = root.firstChildElement( "VideoFilter" ); !e.isNull(); e = e.nextSiblingElement( "VideoFilter" ) ) {
		bool error = false;
		QSharedPointer<Filter> f = XMLizer::readFilter( e, false, error );
		if ( error || f.isNull() )
			continue;
		if ( !user && (f->getIdentifier() == "GLOverlayText" || f->getIdentifier() == "GLCredits") )
			translateText( f );
		f->setPosition( position );
		double offset = f->getPositionOffset(), saved = f->getLength(), made = length * MICROSECOND;
		f->setPositionOffset( 0 );
		f->setLength( clipLength );
		if ( keepTiming && ( f->getSnap() == Filter::SNAPSTART || f->getSnap() == Filter::SNAPEND ) ) {
			double l = qMin( saved > 0 ? saved : clipLength, clipLength );
			f->setLength( l );
			if ( f->getSnap() == Filter::SNAPEND )
				f->setPositionOffset( clipLength - l );
		}
		// the ones of the application say nothing of the time, and the length of a clip is kept to a tenth of a second
		else if ( keepTiming && saved > 0 && made > 0 && !( offset <= TIMETOLERANCE && offset + saved >= made - TIMETOLERANCE ) ) {
			double start = qBound( 0.0, offset / made, 1.0 ), end = qBound( start, ( offset + saved ) / made, 1.0 );
			f->setPositionOffset( start * clipLength );
			f->setLength( qMax( ( end - start ) * clipLength, 0.0 ) );
		}
		list << f.staticCast<GLFilter>();
	}
	return list;
}



QImage Preset::thumbnail( int width, int height, const QImage &background ) const
{
	// the effects are drawn on a frame as big as the one of the player, then the part which is used is zoomed on
	const int W = 960, H = 540;
	QImage frame( W, H, QImage::Format_RGB32 );
	frame.fill( QColor( 55, 60, 70 ) );
	if ( !background.isNull() ) {
		QPainter painter( &frame );
		painter.setRenderHint( QPainter::SmoothPixmapTransform );
		QImage scaled = background.scaled( W, H, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation );
		painter.drawImage( QPoint( ( W - scaled.width() ) / 2, ( H - scaled.height() ) / 2 ), scaled );
	}
	QRect used;
	{
		QPainter painter( &frame );
		painter.setRenderHint( QPainter::SmoothPixmapTransform );
		// halfway, but not too late: the credits are well in by then
		double moment = qMin( length / 2.0, 8.0 ) * MICROSECOND;
		foreach ( QSharedPointer<GLFilter> f, createFilters( 0, length * MICROSECOND ) ) {
			QRect where;
			if ( f->paintPreview( painter, moment, W, H, where ) )
				used = used.united( where.intersected( QRect( 0, 0, W, H ) ) );
		}
	}

	QRect crop( 0, 0, W, H );
	if ( !used.isNull() && used.width() > 0 && used.height() > 0 ) {
		// room around, the shape of the frame, and not too close
		int margin = qMax( used.width(), used.height() ) / 8 + 6;
		double w = used.width() + 2 * margin, h = used.height() + 2 * margin;
		if ( w * H < h * W )
			w = h * W / H;
		else
			h = w * H / W;
		w = qBound( W / 3.0, w, (double)W );
		h = w * H / W;
		double cx = used.center().x();
		// something as wide as the picture (a band): its beginning, large enough to be read
		if ( used.width() > W * 0.8 ) {
			w = W / 2.5;
			h = w * H / W;
			cx = used.left() + w / 2.0;
		}
		double x = qBound( 0.0, cx - w / 2.0, W - w ), y = qBound( 0.0, used.center().y() - h / 2.0, H - h );
		crop = QRectF( x, y, w, h ).toAlignedRect().intersected( QRect( 0, 0, W, H ) );
	}
	return frame.copy( crop ).scaled( width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );
}



QString Preset::userDirectory()
{
	QDir dir = QDir::home();
	if ( !dir.cd( MACHINTRUC_DIR ) ) {
		if ( !dir.mkdir( MACHINTRUC_DIR ) || !dir.cd( MACHINTRUC_DIR ) )
			return QString();
	}
	if ( !dir.cd( "presets" ) ) {
		if ( !dir.mkdir( "presets" ) || !dir.cd( "presets" ) )
			return QString();
	}
	return dir.absolutePath();
}



Preset Preset::read( const QString &file, bool user )
{
	Preset preset;
	QFile f( file );
	if ( !f.open( QIODevice::ReadOnly ) )
		return preset;
	if ( !preset.doc.setContent( &f ) || preset.doc.documentElement().tagName() != "Preset" ) {
		preset.doc.clear();
		return preset;
	}
	QDomElement root = preset.doc.documentElement();
	preset.key = file;
	preset.user = user;
	preset.name = root.attribute( "name", QFileInfo( file ).baseName() );
	preset.category = TITLES;
	for ( int i = 0; i < CATEGORYCOUNT; ++i ) {
		if ( root.attribute( "category" ) == CATEGORYIDS[i] )
			preset.category = i;
	}
	preset.length = qBound( 0.5, XMLizer::number( root.attribute( "length" ), 5.0 ), 3600.0 );
	// the files made before there were bases are for blank clips
	if ( root.hasAttribute( "base" ) )
		preset.base = root.attribute( "base" ) == NOBASE ? QString() : root.attribute( "base" );
	return preset;
}



QList<Preset> Preset::readDirectory( const QString &path, bool user )
{
	QList<Preset> list;
	if ( path.isEmpty() )
		return list;
	QDir dir( path );
	foreach ( const QFileInfo &info, dir.entryInfoList( QStringList() << QString( "*" ) + EXTENSION, QDir::Files, QDir::Name ) ) {
		Preset preset = read( info.filePath(), user );
		if ( !preset.key.isEmpty() )
			list << preset;
	}
	return list;
}



QList<Preset> Preset::shipped()
{
	QList<Preset> list = readDirectory( ":/presets", false );
	// by category, then in the order of the files
	std::stable_sort( list.begin(), list.end(), []( const Preset &a, const Preset &b ) { return a.category < b.category; } );
	return list;
}



QList<Preset> Preset::mine()
{
	return readDirectory( userDirectory(), true );
}



QList<Preset> Preset::all()
{
	return shipped() + mine();
}



bool Preset::exists( const QString &name )
{
	foreach ( const Preset &preset, mine() ) {
		if ( preset.name.compare( name, Qt::CaseInsensitive ) == 0 )
			return true;
	}
	return false;
}



QString Preset::save( const QString &name, int category, double length, const QList< QSharedPointer<GLFilter> > &filters, bool replace,
	const QString &base )
{
	QString title = name.simplified();
	QString directory = userDirectory();
	if ( title.isEmpty() || directory.isEmpty() || filters.isEmpty() )
		return QString();

	QString file;
	if ( replace ) {
		foreach ( const Preset &preset, mine() ) {
			if ( preset.name.compare( title, Qt::CaseInsensitive ) == 0 )
				file = preset.key;
		}
	}
	if ( file.isEmpty() ) {
		// the name of the preset, made safe for a file, and not one which is taken
		QString base = title;
		base.replace( QRegularExpression( "[^\\w\\- ]", QRegularExpression::UseUnicodePropertiesOption ), "" );
		base = base.simplified().replace( ' ', '_' );
		if ( base.isEmpty() )
			base = "preset";
		file = directory + "/" + base + EXTENSION;
		for ( int i = 2; QFile::exists( file ); ++i )
			file = directory + "/" + base + "-" + QString::number( i ) + EXTENSION;
	}

	return write( file, title, category, length, filters, base ) ? file : QString();
}



bool Preset::write( const QString &file, const QString &name, int category, double length, const QList< QSharedPointer<GLFilter> > &filters,
	const QString &base )
{
	QDomDocument document;
	QDomElement root = document.createElement( "Preset" );
	document.appendChild( root );
	root.setAttribute( "version", 1 );
	root.setAttribute( "name", name );
	root.setAttribute( "category", categoryId( category ) );
	root.setAttribute( "length", QString::number( length, 'f', 2 ) );
	root.setAttribute( "base", base.isEmpty() ? QString( NOBASE ) : base );
	foreach ( QSharedPointer<GLFilter> f, filters )
		XMLizer::writeFilter( document, root, false, f.staticCast<Filter>() );

	QFile out( file );
	if ( !out.open( QIODevice::WriteOnly | QIODevice::Truncate ) )
		return false;
	out.write( document.toByteArray( 1 ) );
	return true;
}



bool Preset::remove( const Preset &preset )
{
	return preset.user && QFile::remove( preset.key );
}
