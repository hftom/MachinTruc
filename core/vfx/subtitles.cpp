#include <algorithm>

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QMutex>
#include <QRegularExpression>
#include <QStringList>

#include "subtitles.h"



bool Subtitles::parse( const QString &content, QVector<Entry> &entries )
{
	static const QRegularExpression timing(
		"^\\s*(\\d+):(\\d+):(\\d+)[,.](\\d+)\\s*-->\\s*(\\d+):(\\d+):(\\d+)[,.](\\d+)" );
	// <i>, <font ...>, and {\an8} like positioning codes
	static const QRegularExpression markup( "<[^>]*>|\\{[^}]*\\}" );

	QStringList lines = content.split( '\n' );
	entries.clear();
	for ( int i = 0; i < lines.count(); ++i ) {
		QRegularExpressionMatch m = timing.match( lines[i] );
		if ( !m.hasMatch() )
			continue;
		double t[2];
		for ( int k = 0; k < 2; ++k ) {
			QString fraction = m.captured( 4 + 4 * k );
			t[k] = m.captured( 1 + 4 * k ).toInt() * 3600 + m.captured( 2 + 4 * k ).toInt() * 60 + m.captured( 3 + 4 * k ).toInt()
				+ ("0." + fraction).toDouble();
		}
		QStringList text;
		for ( ++i; i < lines.count(); ++i ) {
			QString line = lines[i].trimmed();
			if ( line.isEmpty() )
				break;
			line.remove( markup );
			if ( !line.isEmpty() )
				text << line;
		}
		if ( t[1] > t[0] && !text.isEmpty() ) {
			Entry e;
			e.start = t[0];
			e.end = t[1];
			e.text = text.join( "\n" );
			entries.append( e );
		}
	}
	std::stable_sort( entries.begin(), entries.end(), []( const Entry &a, const Entry &b ) { return a.start < b.start; } );
	return !entries.isEmpty();
}



QSharedPointer<const Subtitles> Subtitles::load( const QString &path )
{
	// asked at every frame: don't parse the same file again
	static QMutex mutex;
	static QMap< QString, QSharedPointer<const Subtitles> > cache;

	QFileInfo info( path );
	if ( path.isEmpty() || !info.isFile() || info.size() > (10 << 20) )
		return QSharedPointer<const Subtitles>();
	QString key = path + "|" + QString::number( info.lastModified().toMSecsSinceEpoch() );

	QMutexLocker ml( &mutex );
	if ( cache.contains( key ) )
		return cache.value( key );

	QSharedPointer<const Subtitles> result;
	QFile file( path );
	if ( file.open( QIODevice::ReadOnly ) ) {
		QByteArray bytes = file.readAll();
		QString content = QString::fromUtf8( bytes );
		// older files are often not in UTF-8
		if ( content.contains( QChar::ReplacementCharacter ) )
			content = QString::fromLatin1( bytes );
		if ( content.startsWith( QChar( 0xfeff ) ) )
			content.remove( 0, 1 );
		Subtitles *s = new Subtitles();
		if ( parse( content, s->entries ) )
			result = QSharedPointer<const Subtitles>( s );
		else
			delete s;
	}
	cache.insert( key, result );
	return result;
}



int Subtitles::indexAt( double time ) const
{
	// the latest started one which is not over
	int i = std::upper_bound( entries.begin(), entries.end(), time, []( double t, const Entry &e ) { return t < e.start; } ) - entries.begin();
	// A long one stays while others begin and end: back as far as one can still be shown. None lasts an hour, which
	// stops the search where it could not find anything.
	const double longest = 3600.0;
	for ( int k = i - 1; k >= 0 && entries[k].start > time - longest; --k ) {
		if ( time < entries[k].end )
			return k;
	}
	return -1;
}
