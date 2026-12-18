#include <math.h>

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QMutex>
#include <QRegularExpression>
#include <QTextStream>

#include "cubelut.h"

#define BUILTIN_SIZE 33
#define MAX_SIZE 129



namespace {

struct Rgb {
	float r, g, b;
};

float clamp01( float v ) { return qBound( 0.0f, v, 1.0f ); }
float luma( const Rgb &c ) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }
float smooth( float a, float b, float x )
{
	float t = clamp01( (x - a) / (b - a) );
	return t * t * (3.0f - 2.0f * t);
}
float mixf( float a, float b, float t ) { return a + (b - a) * t; }

// S curve, black and white stay in place
float contrast( float v, float amount ) { return mixf( v, smooth( 0.0f, 1.0f, v ), amount ); }
Rgb contrast( const Rgb &c, float amount )
{
	Rgb o = { contrast( c.r, amount ), contrast( c.g, amount ), contrast( c.b, amount ) };
	return o;
}

Rgb saturate( const Rgb &c, float s )
{
	float y = luma( c );
	Rgb o = { clamp01( mixf( y, c.r, s ) ), clamp01( mixf( y, c.g, s ) ), clamp01( mixf( y, c.b, s ) ) };
	return o;
}

Rgb gamma( const Rgb &c, float r, float g, float b )
{
	Rgb o = { powf( c.r, r ), powf( c.g, g ), powf( c.b, b ) };
	return o;
}

Rgb tealOrange( Rgb c )
{
	float y = luma( c );
	// tint shadows teal and highlights orange, leaving pure black and white alone
	float low = smooth( 0.0f, 0.2f, y ) * (1.0f - smooth( 0.2f, 0.65f, y ));
	float high = smooth( 0.35f, 0.7f, y ) * (1.0f - smooth( 0.75f, 1.0f, y ));
	c.r = clamp01( c.r - 0.09f * low + 0.10f * high );
	c.g = clamp01( c.g + 0.02f * low + 0.02f * high );
	c.b = clamp01( c.b + 0.10f * low - 0.10f * high );
	return saturate( contrast( c, 0.3f ), 1.05f );
}

Rgb warm( Rgb c ) { return gamma( c, 0.85f, 0.97f, 1.2f ); }

Rgb cool( Rgb c ) { return saturate( gamma( c, 1.2f, 1.02f, 0.85f ), 0.9f ); }

Rgb blackAndWhite( Rgb c )
{
	float v = contrast( clamp01( 0.35f * c.r + 0.55f * c.g + 0.1f * c.b ), 0.7f );
	Rgb o = { v, v, v };
	return o;
}

Rgb sepia( Rgb c )
{
	float v = contrast( luma( c ), 0.2f );
	Rgb o = { v, v, v };
	return gamma( o, 0.82f, 1.0f, 1.32f );
}

Rgb fadedFilm( Rgb c )
{
	c = saturate( c, 0.75f );
	float high = smooth( 0.4f, 1.0f, luma( c ) );
	// lifted blacks, softened whites, slightly warm highlights
	c.r = clamp01( 0.09f + c.r * 0.85f + 0.025f * high );
	c.g = clamp01( 0.085f + c.g * 0.845f + 0.01f * high );
	c.b = clamp01( 0.10f + c.b * 0.80f - 0.01f * high );
	return c;
}

float overlay( float base, float top )
{
	return base < 0.5f ? 2.0f * base * top : 1.0f - 2.0f * (1.0f - base) * (1.0f - top);
}

Rgb bleachBypass( Rgb c )
{
	float y = luma( c );
	Rgb o = { mixf( c.r, overlay( y, c.r ), 0.7f ), mixf( c.g, overlay( y, c.g ), 0.7f ), mixf( c.b, overlay( y, c.b ), 0.7f ) };
	return saturate( o, 0.55f );
}

Rgb vivid( Rgb c ) { return saturate( contrast( c, 0.35f ), 1.35f ); }

typedef Rgb (*Style)( Rgb );

struct Builtin {
	const char *id;
	Style style;
};

const Builtin builtins[] = {
	{ "builtin:teal_orange", tealOrange },
	{ "builtin:warm", warm },
	{ "builtin:cool", cool },
	{ "builtin:black_white", blackAndWhite },
	{ "builtin:sepia", sepia },
	{ "builtin:faded_film", fadedFilm },
	{ "builtin:bleach_bypass", bleachBypass },
	{ "builtin:vivid", vivid }
};

const int nbuiltins = sizeof( builtins ) / sizeof( builtins[0] );

}



CubeLut::CubeLut() : size( 0 )
{
	for ( int i = 0; i < 3; ++i ) {
		domainMin[i] = 0.0f;
		domainMax[i] = 1.0f;
	}
}



QStringList CubeLut::builtinIds()
{
	QStringList list;
	for ( int i = 0; i < nbuiltins; ++i )
		list.append( builtins[i].id );
	return list;
}



QSharedPointer<CubeLut> CubeLut::load( const QString &id )
{
	// the movit chain is often rebuilt, don't parse the same file again and again
	static QMutex mutex;
	static QMap< QString, QSharedPointer<CubeLut> > cache;

	bool builtin = id.startsWith( "builtin:" );
	QString key = id;
	if ( !builtin )
		key += "|" + QString::number( QFileInfo( id ).lastModified().toMSecsSinceEpoch() );

	QMutexLocker locker( &mutex );
	if ( cache.contains( key ) )
		return cache.value( key );

	QSharedPointer<CubeLut> lut( new CubeLut() );
	if ( !(builtin ? lut->makeBuiltin( id ) : lut->readFile( id )) )
		return QSharedPointer<CubeLut>();

	cache.insert( key, lut );
	return lut;
}



bool CubeLut::makeBuiltin( const QString &id )
{
	Style style = NULL;
	for ( int i = 0; i < nbuiltins; ++i ) {
		if ( id == builtins[i].id )
			style = builtins[i].style;
	}
	if ( !style )
		return false;

	size = BUILTIN_SIZE;
	data.reserve( size * size * size * 3 );
	float step = 1.0f / (size - 1);
	for ( int b = 0; b < size; ++b ) {
		for ( int g = 0; g < size; ++g ) {
			for ( int r = 0; r < size; ++r ) {
				Rgb in = { r * step, g * step, b * step };
				Rgb out = style( in );
				data << clamp01( out.r ) << clamp01( out.g ) << clamp01( out.b );
			}
		}
	}
	return true;
}



bool CubeLut::readFile( const QString &path )
{
	QFile file( path );
	// a 129^3 table is about 60MB
	if ( !file.open( QIODevice::ReadOnly | QIODevice::Text ) || file.size() > (100 << 20) )
		return false;

	QTextStream stream( &file );
	const QRegularExpression spaces( "\\s+" );
	while ( !stream.atEnd() ) {
		QString line = stream.readLine().trimmed();
		if ( line.isEmpty() || line.startsWith( "#" ) || line.startsWith( "TITLE" ) )
			continue;

		QStringList sl = line.split( spaces );
		bool ok = true, ok1 = true, ok2 = true;
		if ( sl[0] == "LUT_3D_SIZE" && sl.count() == 2 ) {
			size = sl[1].toInt( &ok );
			if ( !ok || size < 2 || size > MAX_SIZE )
				return false;
			data.reserve( size * size * size * 3 );
		}
		else if ( (sl[0] == "DOMAIN_MIN" || sl[0] == "DOMAIN_MAX") && sl.count() == 4 ) {
			float *d = sl[0] == "DOMAIN_MIN" ? domainMin : domainMax;
			d[0] = sl[1].toFloat( &ok );
			d[1] = sl[2].toFloat( &ok1 );
			d[2] = sl[3].toFloat( &ok2 );
		}
		else if ( sl[0] == "LUT_3D_INPUT_RANGE" && sl.count() == 3 ) {
			float min = sl[1].toFloat( &ok );
			float max = sl[2].toFloat( &ok1 );
			for ( int i = 0; i < 3; ++i ) {
				domainMin[i] = min;
				domainMax[i] = max;
			}
		}
		else if ( sl.count() == 3 ) {
			float r = sl[0].toFloat( &ok );
			float g = sl[1].toFloat( &ok1 );
			float b = sl[2].toFloat( &ok2 );
			if ( !size || data.count() >= size * size * size * 3 )
				return false;
			data << r << g << b;
		}
		else {
			// 1D tables and unknown keywords are not supported
			return false;
		}

		if ( !ok || !ok1 || !ok2 )
			return false;
	}

	for ( int i = 0; i < 3; ++i ) {
		if ( !(domainMax[i] > domainMin[i]) )
			return false;
	}

	return size && data.count() == size * size * size * 3;
}
