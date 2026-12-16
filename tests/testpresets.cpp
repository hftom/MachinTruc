#include <QDir>
#include <QFile>
#include <QImage>

#include "engine/filtercollection.h"
#include "engine/util.h"
#include "gui/presets.h"
#include "vfx/glshape.h"
#include "vfx/overlayanim.h"
#include "vfx/overlaytext.h"

#include "testpresets.h"
#include "testutil.h"



namespace {

typedef QSharedPointer<GLFilter> Fx;

Fx make( const QString &id )
{
	return FilterCollection::getGlobalInstance()->createVideoFilter( id ).staticCast<GLFilter>();
}

// a shape with what is not the default
Fx shape( int kind, double w, double h, double x, double y, const QColor &fill )
{
	Fx f = make( "GLShape" );
	set( *f, "shape", kind );
	set( *f, "width", w );
	set( *f, "height", h );
	set( *f, "xOffset", x );
	set( *f, "yOffset", y );
	set( *f, "fillColor", fill );
	set( *f, "radius", 0.0 );
	return f;
}

Fx text( const QString &words, double size, double x, double y )
{
	Fx f = make( "GLOverlayText" );
	set( *f, "text", words );
	set( *f, "size", size );
	set( *f, "xOffset", x );
	set( *f, "yOffset", y );
	return f;
}

void animate( Fx f, int kind, double in = 0.5, double out = 0.5, double delay = 0 )
{
	set( *f, "animation", kind );
	set( *f, "inDuration", in );
	set( *f, "outDuration", out );
	set( *f, "delay", delay );
}

struct Shipped {
	QString file, name;
	int category;
	double length;
	QList<Fx> filters;
};

// What the application brings: the stacks of a shape and of a text which are made to be put on a blank clip.
QList<Shipped> shippedList()
{
	QList<Shipped> list;
	auto add = [&]( const QString &file, const QString &name, int category, double length, const QList<Fx> &filters ) {
		Shipped s;
		s.file = file;
		s.name = name;
		s.category = category;
		s.length = length;
		s.filters = filters;
		list << s;
	};

	{
		// a dark banner with an accent bar, which comes out of the left edge, and the name which fades in
		Fx banner = shape( ShapeSpec::RECTANGLE, 42, 15, -24, 32, QColor( 20, 33, 61, 235 ) );
		animate( banner, OverlayAnimation::MASKLEFT, 0.6 );
		Fx bar = shape( ShapeSpec::RECTANGLE, 1.2, 15, -44.4, 32, QColor( 255, 176, 0 ) );
		animate( bar, OverlayAnimation::MASKLEFT, 0.6 );
		Fx name = text( "Your name\nYour title", 4.2, -24, 32 );
		set( *name, "align", 1 );
		animate( name, OverlayAnimation::FADE, 0.5, 0.5, 0.4 );
		add( "lower_third", "Lower third", Preset::BANNERS, 6, QList<Fx>() << banner << bar << name );
	}
	{
		// a band over the whole width, with a text going by
		Fx band = shape( ShapeSpec::RECTANGLE, 100, 9, 0, 45, QColor( 150, 20, 30, 240 ) );
		animate( band, OverlayAnimation::SLIDEBOTTOM, 0.5 );
		Fx news = text( "Breaking news: the text of your ticker goes by here", 4.5, 0, 45 );
		set( *news, "motion", 1 );
		set( *news, "window", 98.0 );
		animate( news, OverlayAnimation::NONE );
		add( "news_ticker", "News ticker", Preset::BANNERS, 10, QList<Fx>() << band << news );
	}
	{
		// the name on a colored label which comes in from the side
		Fx label = text( "Your name", 4.5, -30, 36 );
		set( *label, "boxShape", ShapeSpec::ROUNDED );
		set( *label, "boxColor", QColor( 205, 30, 40 ) );
		set( *label, "radius", 30.0 );
		animate( label, OverlayAnimation::SLIDELEFT, 0.5 );
		add( "name_label", "Name label", Preset::BANNERS, 6, QList<Fx>() << label );
	}
	{
		Fx title = text( "Your title", 11, 0, 0 );
		set( *title, "boxColor", QColor( 205, 30, 40 ) );
		set( *title, "reveal", 2 );
		set( *title, "padding", 60.0 );
		animate( title, OverlayAnimation::FADE, 1.2 );
		add( "title_in_a_box", "Title in a box", Preset::TITLES, 5, QList<Fx>() << title );
	}
	{
		Fx title = text( "Typewriter", 9, 0, 0 );
		set( *title, "reveal", 1 );
		set( *title, "shadow", 4.0 );
		animate( title, OverlayAnimation::NONE, 1.6 );
		add( "typewriter", "Typewriter", Preset::TITLES, 5, QList<Fx>() << title );
	}
	{
		Fx title = text( "Flying letters", 10, 0, 0 );
		set( *title, "reveal", 5 );
		set( *title, "outline", 3.0 );
		animate( title, OverlayAnimation::NONE, 1.5 );
		add( "flying_letters", "Flying letters", Preset::TITLES, 5, QList<Fx>() << title );
	}
	{
		// a round badge in a corner, with its word
		Fx disc = shape( ShapeSpec::ELLIPSE, 13, 23.1, 38, -34, QColor( 205, 30, 40 ) );
		set( *disc, "borderSize", 4.0 );
		set( *disc, "shadow", 8.0 );
		animate( disc, OverlayAnimation::POP, 0.4 );
		Fx word = text( "NEW", 4.2, 38, -34 );
		animate( word, OverlayAnimation::POP, 0.4 );
		add( "round_badge", "Round badge", Preset::BADGES, 5, QList<Fx>() << disc << word );
	}
	{
		Fx bubble = text( "Hello!", 7, 0, -5 );
		set( *bubble, "boxShape", ShapeSpec::BUBBLE );
		set( *bubble, "boxColor", QColor( 255, 255, 255 ) );
		set( *bubble, "textColor", QColor( 20, 20, 20 ) );
		set( *bubble, "tipX", -30.0 );
		set( *bubble, "tipY", 110.0 );
		set( *bubble, "boxShadow", 6.0 );
		animate( bubble, OverlayAnimation::POP, 0.4 );
		add( "speech_bubble", "Speech bubble", Preset::BADGES, 5, QList<Fx>() << bubble );
	}
	{
		// a frame around something, which draws itself with a fade
		Fx frame = shape( ShapeSpec::ROUNDED, 40, 55, 0, 0, QColor( 0, 0, 0, 0 ) );
		set( *frame, "radius", 12.0 );
		set( *frame, "borderSize", 6.0 );
		set( *frame, "borderColor", QColor( 255, 255, 255 ) );
		set( *frame, "shadow", 6.0 );
		animate( frame, OverlayAnimation::POP, 0.4 );
		add( "frame", "Frame", Preset::HIGHLIGHTS, 5, QList<Fx>() << frame );
	}
	{
		Fx circle = shape( ShapeSpec::ELLIPSE, 22, 39.1, 0, 0, QColor( 0, 0, 0, 0 ) );
		set( *circle, "borderSize", 7.0 );
		set( *circle, "borderColor", QColor( 230, 40, 40 ) );
		animate( circle, OverlayAnimation::POP, 0.4 );
		add( "circle", "Circle", Preset::HIGHLIGHTS, 5, QList<Fx>() << circle );
	}
	{
		Fx arrow = shape( ShapeSpec::ARROW, 14, 24.9, 14, 6, QColor( 255, 208, 0 ) );
		set( *arrow, "rotation", 135.0 );
		set( *arrow, "borderSize", 3.0 );
		set( *arrow, "borderColor", QColor( 60, 40, 0 ) );
		set( *arrow, "shadow", 6.0 );
		animate( arrow, OverlayAnimation::POP, 0.4 );
		add( "arrow", "Arrow", Preset::HIGHLIGHTS, 5, QList<Fx>() << arrow );
	}
	return list;
}

}



void TestPresets::initTestCase()
{
	FilterCollection::getGlobalInstance();
}



void TestPresets::writeShippedPresets()
{
	QString dir = qEnvironmentVariable( "PRESETS_DIR" );
	QString images = qEnvironmentVariable( "PRESETS_IMAGES" );
	if ( dir.isEmpty() && images.isEmpty() )
		QSKIP( "PRESETS_DIR says where to write them, PRESETS_IMAGES where to write the thumbnails" );
	foreach ( const Shipped &s, shippedList() ) {
		if ( !dir.isEmpty() )
			QVERIFY( Preset::write( dir + "/" + s.file + ".mtpreset", s.name, s.category, s.length, s.filters ) );
		if ( !images.isEmpty() ) {
			// as the gallery gets them, through the file
			QString file = QDir::temp().filePath( s.file + ".mtpreset" );
			QVERIFY( Preset::write( file, s.name, s.category, s.length, s.filters ) );
		}
	}
}



void TestPresets::everyShippedPresetIsRead()
{
	QList<Preset> list = Preset::shipped();
	// what the files of the application hold: nothing is lost on the way
	QVERIFY( list.count() >= 1 );
	QStringList names;
	foreach ( const Preset &preset, list ) {
		QVERIFY2( !preset.name.isEmpty(), qPrintable( preset.key ) );
		QVERIFY( !preset.user );
		QVERIFY2( !preset.createFilters( 0, 5 * MICROSECOND ).isEmpty(), qPrintable( preset.key ) );
		QVERIFY2( !names.contains( preset.name ), qPrintable( preset.name ) );
		names << preset.name;
	}
	// in the order of the categories
	for ( int i = 1; i < list.count(); ++i )
		QVERIFY( list[i - 1].category <= list[i].category );
}



void TestPresets::presetsKeepTheirEffects()
{
	QDir dir( QDir::temp() );
	QString file = dir.filePath( "kept.mtpreset" );
	Fx banner = shape( ShapeSpec::STAR, 33, 21, 7, -9, QColor( 1, 2, 3, 4 ) );
	Fx words = text( "Kept\nin two lines", 5.5, 1, 2 );
	set( *words, "reveal", 3 );
	QVERIFY( Preset::write( file, "Kept", Preset::BADGES, 7.5, QList<Fx>() << banner << words ) );

	QFile f( file );
	QVERIFY( f.open( QIODevice::ReadOnly ) );
	QDomDocument document;
	QVERIFY( document.setContent( &f ) );
	QCOMPARE( document.documentElement().attribute( "category" ), QString( "badges" ) );
	f.close();

	// the same settings, on the whole clip it is put on, wherever it begins
	QString home = Preset::userDirectory();
	QVERIFY( !home.isEmpty() );
	QVERIFY( QFile::copy( file, home + "/kept.mtpreset" ) );
	Preset kept;
	foreach ( const Preset &p, Preset::mine() ) {
		if ( p.name == "Kept" )
			kept = p;
	}
	QVERIFY( !kept.key.isEmpty() );
	QVERIFY( kept.user );
	QCOMPARE( kept.category, (int)Preset::BADGES );
	QCOMPARE( kept.length, 7.5 );
	QList<Fx> filters = kept.createFilters( 30 * MICROSECOND, 4 * MICROSECOND );
	QCOMPARE( filters.count(), 2 );
	QCOMPARE( filters[0]->getIdentifier(), QString( "GLShape" ) );
	QCOMPARE( filters[1]->getIdentifier(), QString( "GLOverlayText" ) );
	foreach ( Fx f, filters ) {
		QCOMPARE( f->getPosition(), 30.0 * MICROSECOND );
		QCOMPARE( f->getLength(), 4.0 * MICROSECOND );
		QCOMPARE( f->getPositionOffset(), 0.0 );
	}
	QCOMPARE( param( *filters[0], "shape" )->value.toInt(), (int)ShapeSpec::STAR );
	QCOMPARE( param( *filters[0], "width" )->value.toDouble(), 33.0 );
	QCOMPARE( param( *filters[0], "fillColor" )->value.value<QColor>(), QColor( 1, 2, 3, 4 ) );
	QCOMPARE( param( *filters[1], "text" )->value.toString(), QString( "Kept\nin two lines" ) );
	QCOMPARE( param( *filters[1], "reveal" )->value.toInt(), 3 );
	// each time new ones: changing them does not change the preset
	set( *filters[1], "text", "Changed" );
	QCOMPARE( param( *kept.createFilters( 0, MICROSECOND )[1], "text" )->value.toString(), QString( "Kept\nin two lines" ) );
	QVERIFY( Preset::remove( kept ) );
}



void TestPresets::thumbnailsShowTheEffects()
{
	QString images = qEnvironmentVariable( "PRESETS_IMAGES" );
	foreach ( const Shipped &s, shippedList() ) {
		QString file = QDir::temp().filePath( s.file + ".mtpreset" );
		QVERIFY( Preset::write( file, s.name, s.category, s.length, s.filters ) );
		QString home = Preset::userDirectory();
		QVERIFY( QFile::copy( file, home + "/" + s.file + ".mtpreset" ) );
		Preset preset;
		foreach ( const Preset &p, Preset::mine() ) {
			if ( p.name == s.name )
				preset = p;
		}
		QVERIFY2( !preset.key.isEmpty(), qPrintable( s.name ) );
		QImage thumb = preset.thumbnail( 320, 180 );
		QCOMPARE( thumb.size(), QSize( 320, 180 ) );
		// not the dark background alone: something is drawn, and the part used fills the picture
		int different = 0;
		QRgb background = qRgb( 55, 60, 70 );
		for ( int y = 0; y < thumb.height(); y += 2 )
			for ( int x = 0; x < thumb.width(); x += 2 )
				different += thumb.pixel( x, y ) != background;
		QVERIFY2( different > 300, qPrintable( s.name + ": " + QString::number( different ) ) );
		if ( !images.isEmpty() )
			thumb.save( images + "/" + s.file + ".png" );
		QVERIFY( Preset::remove( preset ) );
	}
}



void TestPresets::userPresetsAreSavedReplacedAndDeleted()
{
	foreach ( const Preset &p, Preset::mine() )
		Preset::remove( p );
	QVERIFY( Preset::mine().isEmpty() );
	QVERIFY( !Preset::exists( "My own" ) );

	Fx one = shape( ShapeSpec::DIAMOND, 10, 10, 0, 0, QColor( 9, 9, 9 ) );
	QString first = Preset::save( "  My own  ", Preset::HIGHLIGHTS, 4.0, QList<Fx>() << one );
	QVERIFY( !first.isEmpty() );
	QVERIFY( Preset::exists( "my own" ) );
	// the same name again, not replaced: a file of its own, with the same name for the list
	QString second = Preset::save( "My own", Preset::TITLES, 6.0, QList<Fx>() << one );
	QVERIFY( !second.isEmpty() && second != first );
	QCOMPARE( Preset::mine().count(), 2 );
	// replaced: the file which has the name
	QString third = Preset::save( "My own", Preset::BANNERS, 8.0, QList<Fx>() << one << one, true );
	QVERIFY( third == first || third == second );
	QCOMPARE( Preset::mine().count(), 2 );
	foreach ( const Preset &p, Preset::mine() ) {
		if ( p.key == third ) {
			QCOMPARE( p.category, (int)Preset::BANNERS );
			QCOMPARE( p.createFilters( 0, MICROSECOND ).count(), 2 );
		}
	}
	// a name made of nothing a file can have, and nothing to save
	QVERIFY( !Preset::save( "///", Preset::TITLES, 5.0, QList<Fx>() << one ).isEmpty() );
	QVERIFY( Preset::save( "", Preset::TITLES, 5.0, QList<Fx>() << one ).isEmpty() );
	QVERIFY( Preset::save( "Empty", Preset::TITLES, 5.0, QList<Fx>() ).isEmpty() );

	foreach ( const Preset &p, Preset::mine() )
		QVERIFY( Preset::remove( p ) );
	QVERIFY( Preset::mine().isEmpty() );
	// the ones of the application are not removed
	QVERIFY( Preset::shipped().isEmpty() || !Preset::remove( Preset::shipped().first() ) );
}



void TestPresets::unreadableFilesAreIgnored()
{
	QString home = Preset::userDirectory();
	QVERIFY( !home.isEmpty() );
	QFile broken( home + "/broken.mtpreset" );
	QVERIFY( broken.open( QIODevice::WriteOnly ) );
	broken.write( "<Preset name=\"Broken\"><VideoFilter><Name>Nothing</Name></VideoFilter>" );
	broken.close();
	QFile other( home + "/other.mtpreset" );
	QVERIFY( other.open( QIODevice::WriteOnly ) );
	other.write( "<NotAPreset/>" );
	other.close();
	QFile unknown( home + "/unknown.mtpreset" );
	QVERIFY( unknown.open( QIODevice::WriteOnly ) );
	unknown.write( "<Preset name=\"Unknown\" category=\"nothing\" length=\"nan\"><VideoFilter><Name>NoSuchEffect</Name></VideoFilter></Preset>" );
	unknown.close();
	// the first two are not presets; the third is, with what could not be read left out
	QList<Preset> mine = Preset::mine();
	QCOMPARE( mine.count(), 1 );
	QCOMPARE( mine[0].name, QString( "Unknown" ) );
	QCOMPARE( mine[0].category, (int)Preset::TITLES );
	QCOMPARE( mine[0].length, 5.0 );
	QVERIFY( mine[0].createFilters( 0, MICROSECOND ).isEmpty() );
	broken.remove();
	other.remove();
	unknown.remove();
}
