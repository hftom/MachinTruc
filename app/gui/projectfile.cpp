#include <QSaveFile>

#include <QCoreApplication>
#include <QEventLoop>
#include <QSet>
#include <cmath>
#include <functional>

#include "projectfile.h"

namespace {
// a file with more tracks than this is not one of ours
const int MAXTRACKS = 256;

}



// The window is alive while a big project loads (paint, timers, the thread of the thumbnails), but what the user does is left
// for later: to open another project or start a new one in the middle of a loading breaks it.
void ProjectFile::pumpUiEvents()
{
	QCoreApplication::processEvents( QEventLoop::ExcludeUserInputEvents, 5 );
}



bool ProjectFile::loadProject( QString filename, QList<Source*> builtin )
{
	document = QDomDocument();
	QFile file( filename );
	if ( !file.open( QIODevice::ReadOnly ) ) {
		qDebug() << "can't open file.";
		return false;;
	}
	if ( !document.setContent( &file ) ) {
		file.close();
		qDebug() << "can't set document content.";
		return false;
	}
	file.close();

	QDomElement rootElement = document.documentElement();
	if ( rootElement.tagName() != "MachinTruc" ) {
		qDebug() << "root != MachinTruc" << rootElement.tagName();
		return false;
	}
	
	QString s = rootElement.attribute( "width" );
	if ( s.isEmpty() || s.toInt() < 1 || s.toInt() > MAXPROJECTWIDTH )
		return false;
	projectProfile.setVideoWidth( s.toInt() );
	s = rootElement.attribute( "height" );
	if ( s.isEmpty() || s.toInt() < 1 || s.toInt() > MAXPROJECTHEIGHT )
		return false;
	projectProfile.setVideoHeight( s.toInt() );
	s = rootElement.attribute( "sar" );
	double sar = XMLizer::number( s );
	if ( s.isEmpty() || sar < MINPROJECTSAR || sar >= MAXPROJECTSAR )
		return false;
	projectProfile.setVideoSAR( sar );
	s = rootElement.attribute( "fps" );
	double fps = XMLizer::number( s );
	if ( s.isEmpty() || fps < 5 || fps > 120 )
		return false;
	projectProfile.setVideoFrameRate( fps );
	projectProfile.setVideoFrameDuration( MICROSECOND / fps );
	s = rootElement.attribute( "interlace" );
	if ( s.isEmpty() )
		return false;
	projectProfile.setVideoInterlaced( s.toInt() );
	s = rootElement.attribute( "tff" );
	if ( s.isEmpty() )
		return false;
	projectProfile.setVideoTopFieldFirst( s.toInt() );
	s = rootElement.attribute( "samplerate" );
	if ( s.isEmpty() || s.toInt() < 1000 || s.toInt() > 192000 )
		return false;
	//projectProfile.setAudioSampleRate( s.toInt() );
	s = rootElement.attribute( "channels" );
	if ( s.isEmpty() || s.toInt() < 2 || s.toInt() > 8 )
		return false;
	//projectProfile.setAudioChannels( s.toInt() );
	s = rootElement.attribute( "layout" );
	if ( s.isEmpty() )
		return false;
	//projectProfile.setAudioLayout( s.toInt() );
	backupFilename = rootElement.attribute( "backup" );
	
	QDomNodeList nodes = rootElement.childNodes();
	
	// get all "Source"
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "Source" ) {
			readSource( e );
			pumpUiEvents();
		}
	}
	
	builtinSources = builtin;
	
	// get all "Scene", all of them made before their clips are read: the clips of one can show another
	QList<QDomElement> sceneElements;
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "Scene" ) {
			sceneElements.append( e );
			createScene( e );
		}
	}
	// the sources to show them, which the clips name
	foreach ( Scene *scene, sceneList )
		builtinSources.append( scene->source() );
	for ( int i = 0; i < sceneElements.count(); ++i ) {
		readScene( sceneElements[i], sceneList[i] );
		// the views and the editing want a track
		if ( sceneList[i]->tracks.isEmpty() )
			sceneList[i]->tracks.append( new Track() );
		pumpUiEvents();
	}
	breakTimelineCycles();
	
	if ( !sceneList.count() ) {
		while ( !sourcesList.isEmpty() )
			delete sourcesList.takeFirst();
		return false;
	}
	
	return true;
}



void ProjectFile::readSource( QDomElement &element )
{
	QString name;
	int type = InputBase::UNDEF;
	double startTime = 0;
	double duration = 0;
	qint64 size = 0;
	double fps = 0;
	int width = 0;
	int height = 0;
	double sar = 0;
	bool ilace = false;
	bool tff = true;
	int csp = 0;
	int cprim = 0;
	bool fullRange = false;
	int chromaloc = 0;
	int gamma = 0;
	QString vcodec;
	int arate = 0;
	int achannels = 0;
	int aformat = -1;
	int alayout = -1;
	QString acodec;
	QString layoutName;
	
	type = element.attribute( "type" ).toInt();
	if ( type < 1 || type >= InputBase::LAST )
		type = 0;
	duration = qMax( 1.0, XMLizer::number( element.attribute( "duration" ) ) );
	startTime = XMLizer::number( element.attribute( "startTime" ) );
	fps = XMLizer::number( element.attribute( "fps" ) );
	if ( fps < 1 || fps > 3000 )
		fps = 0;
	width = element.attribute( "width" ).toInt();
	if ( width < 2 || width > MAXPROJECTWIDTH )
		width = 0;
	height = element.attribute( "height" ).toInt();
	if ( height < 2 || height > MAXPROJECTHEIGHT )
		height = 0;
	sar = XMLizer::number( element.attribute( "sar" ) );
	if ( sar < 0.5 || sar > 5 )
		sar = 0;
	ilace = element.attribute( "ilace" ).toInt() > 0;
	tff = element.attribute( "tff" ).toInt() > 0;
	csp = element.attribute( "csp" ).toInt();
	if ( csp < 1 || csp >= Profile::SPC_LAST )
		csp = 0;
	cprim = element.attribute( "cprim" ).toInt();
	if ( cprim < 1 || cprim >= Profile::PRI_LAST )
		cprim = 0;
	fullRange = element.attribute( "fullRange" ).toInt() > 0;
	chromaloc = element.attribute( "chromaloc" ).toInt();
	if ( chromaloc < 1 || chromaloc >= Profile::LOC_LAST )
		chromaloc = 0;
	gamma = element.attribute( "gamma" ).toInt();
	if ( gamma < 1 || gamma >= Profile::GAMMA_LAST )
		gamma = 0;
	vcodec = element.attribute( "vcodec" );
	arate = element.attribute( "arate" ).toInt();
	if ( arate < 1000 || arate > 256000 )
		arate = 0;
	achannels = element.attribute( "achannels" ).toInt();
	if ( achannels < 1 || achannels > 8 )
		achannels = 0;
	aformat = element.attribute( "aformat" ).toInt();
	if ( aformat < 0 || aformat >= Profile::SAMPLE_LAST )
		aformat = -1;
	alayout = element.attribute( "alayout" ).toInt();
	if ( alayout < 0 || alayout >= Profile::LAYOUT_LAST )
		alayout = -1;
	acodec = element.attribute( "acodec" );
	layoutName = element.attribute( "layoutName" );

	QDomNodeList nodes = element.childNodes();
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "Name" )
			name = e.text();
		else if ( e.tagName() == "Size" )
			size = e.text().toLongLong();
	}
	
	Profile prof;
	prof.setStreamStartTime( startTime );
	prof.setStreamDuration( duration );
	prof.setVideoFrameRate( fps );
	if ( fps != 0 )
		prof.setVideoFrameDuration( MICROSECOND / fps );
	if ( width )
		prof.setVideoWidth( width );
	if (height)
		prof.setVideoHeight( height );
	if (sar)
		prof.setVideoSAR( sar );
	prof.setVideoInterlaced( ilace );
	prof.setVideoTopFieldFirst( tff );
	prof.setStreamStartTime( startTime );
	prof.setStreamDuration( duration );
	prof.setVideoColorSpace( csp );
	prof.setVideoColorPrimaries( cprim );
	prof.setVideoColorFullRange( fullRange );
	prof.setVideoChromaLocation( chromaloc );
	prof.setVideoGammaCurve( gamma );
	prof.setVideoCodecName( vcodec );
	if ( width == 0 || height == 0 || sar == 0 )
		prof.setHasVideo( false );
	prof.setAudioSampleRate( arate );
	prof.setAudioChannels( achannels );
	prof.setAudioFormat( aformat );
	prof.setAudioLayout( alayout );
	prof.setAudioCodecName( acodec );
	prof.setAudioLayoutName( layoutName );
	if ( arate == 0 || achannels == 0 || aformat == -1 || alayout == -1 )
		prof.setHasAudio( false );
	
	if ( name.isEmpty() ) {
		readError = true;
		return;
	}

	if (name == "Blank") {
		// old version, ignore Blank as source
		return;
	}
	
	// sourcesList must _not_ have duplicates.
	for ( int i = 0; i < sourcesList.count(); ++i ) {
		if ( sourcesList[i]->getFileName() == name ) {
			readError = true;
			return;
		}
	}
	
	QFileInfo info( name );
	if ( !info.exists() && type != InputBase::GLSL )
		return;
	Source *source;
	if ( duration == 0 || info.size() != size || type == 0 || (!prof.hasVideo() && !prof.hasAudio()) ) {
		source = new Source( name );
	}
	else {
		source = new Source( (InputBase::InputType)type, name, prof );
	}
	sourcesList.append( source );

	// the properties set by the user, kept even if the file is probed again
	int forced = 0;
	Profile values;
	double osar = XMLizer::number( element.attribute( "o_sar" ) );
	if ( osar >= 0.1 && osar <= 10 ) {
		forced |= Profile::FORCE_SAR;
		values.setVideoSAR( osar );
	}
	if ( element.hasAttribute( "o_ilace" ) ) {
		int il = element.attribute( "o_ilace" ).toInt();
		forced |= Profile::FORCE_INTERLACE;
		values.setVideoInterlaced( il > 0 );
		values.setVideoTopFieldFirst( il != 2 );
	}
	int value = element.attribute( "o_csp" ).toInt();
	if ( value > 0 && value < Profile::SPC_LAST ) {
		forced |= Profile::FORCE_COLORSPACE;
		values.setVideoColorSpace( value );
	}
	value = element.attribute( "o_cprim" ).toInt();
	if ( value > 0 && value < Profile::PRI_LAST ) {
		forced |= Profile::FORCE_PRIMARIES;
		values.setVideoColorPrimaries( value );
	}
	value = element.attribute( "o_gamma" ).toInt();
	if ( value > 0 && value < Profile::GAMMA_LAST ) {
		forced |= Profile::FORCE_GAMMA;
		values.setVideoGammaCurve( value );
	}
	if ( element.hasAttribute( "o_range" ) ) {
		forced |= Profile::FORCE_RANGE;
		values.setVideoColorFullRange( element.attribute( "o_range" ).toInt() > 0 );
	}
	source->setOverrides( forced, values );
	// not set if the file has changed and is probed again
	if ( source->getType() ) {
		source->setInPoint( XMLizer::number( element.attribute( "in" ) ) );
		source->setOutPoint( XMLizer::number( element.attribute( "out" ) ), 0 );
	}

	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "VideoFilter" ) {
			QSharedPointer<Filter> f = XMLizer::readFilter( e, false, readError );
			if ( !f.isNull() ) {
				if ( f->getIdentifier() == "GLStabilize" ) {
					GLStabilize *stab = (GLStabilize*)f.data();
					stab->setSource( source );
				}
				source->videoFilters.append( f.staticCast<GLFilter>() );
			}
		}
		else if ( e.tagName() == "AudioFilter" ) {
			QSharedPointer<Filter> f = XMLizer::readFilter( e, true, readError );
			if ( !f.isNull() )
				source->audioFilters.append( f.staticCast<AudioFilter>() );
		}
	}
}



void ProjectFile::createScene( QDomElement &element )
{
	Scene *scene = new Scene( projectProfile );
	sceneList.append( scene );
	scene->setName( element.attribute( "name" ) );
	if ( element.hasAttribute( "id" ) ) {
		// the clips name the timeline they show by its id: two of the same would be mixed up
		// (the second one gets another when it is made a source)
		QString id = element.attribute( "id" );
		bool taken = false;
		for ( int i = 0; i < sceneList.count() - 1; ++i )
			taken |= sceneList[i]->id() == id;
		if ( taken )
			readError = true;
		else
			scene->setId( id );
	}
	if ( element.hasAttribute( "zoneIn" ) )
		scene->setZoneIn( XMLizer::number( element.attribute( "zoneIn" ), -1 ) );
	if ( element.hasAttribute( "zoneOut" ) )
		scene->setZoneOut( XMLizer::number( element.attribute( "zoneOut" ), -1 ) );
}



void ProjectFile::readScene( QDomElement &element, Scene *scene )
{
	QDomNodeList nodes = element.childNodes();
	
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;

		if ( e.tagName().startsWith( "Track" ) ) {
			QString s = e.tagName().remove( "Track" );
			bool ok;
			int index = s.toInt( &ok );
			if ( ok && index >= 0 && index < MAXTRACKS )
				readTrack( e, scene, index );
			else
				readError = true;
		}
		pumpUiEvents();
	}
}



void ProjectFile::readTrack( QDomElement &element, Scene *scene, int index )
{	
	for ( int i = scene->tracks.count(); i <= index; ++i )
		scene->tracks.append( new Track() );
	scene->tracks.at(index)->setAudioMuted( element.attribute( "audioMuted" ).toInt() != 0 );
	scene->tracks.at(index)->setVideoMuted( element.attribute( "videoMuted" ).toInt() != 0 );
	
	QDomNodeList nodes = element.childNodes();
	
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "Clip" ) {
			Clip *clip = XMLizer::readClip( e, &sourcesList, &builtinSources, scene, readError );
			if (clip) {
				double posInTrack = clip->position();
				if ( !scene->canMove( clip, clip->length(), posInTrack, index ) ) {
					delete clip;
					readError = true;
				}
				else {
					scene->addClip( clip, index );
				}
			}
		}
		pumpUiEvents();
	}
}



// A timeline which shows itself, directly or through others, would be read for ever: the clips
// which close such a loop are removed, in the order of the file.
void ProjectFile::breakTimelineCycles()
{
	QSet<Scene*> done;
	QList<Scene*> path;
	std::function<void( Scene* )> visit = [&]( Scene *scene ) {
		if ( done.contains( scene ) )
			return;
		path.append( scene );
		foreach ( Track *t, scene->tracks ) {
			for ( int i = 0; i < t->clipCount(); ++i ) {
				Clip *clip = t->clipAt( i );
				Scene *inside = clip->getSource()->getTimeline();
				if ( !inside )
					continue;
				if ( path.contains( inside ) ) {
					scene->removeClip( clip );
					delete clip;
					readError = true;
					--i;
				}
				else
					visit( inside );
			}
		}
		path.removeLast();
		done.insert( scene );
	};
	foreach ( Scene *scene, sceneList )
		visit( scene );
}



QByteArray ProjectFile::content( QList<Source*> sources, Sampler *sampler, QString backupProjectFilename )
{
	document =  QDomDocument( "MachinTrucVideoEdit" );
	QDomElement root = document.createElement( "MachinTruc" );
	document.appendChild( root );
	
	Profile prof = sampler->getCurrentScene()->getProfile();
	root.setAttribute( "width", QString::number( prof.getVideoWidth() ) );
	root.setAttribute( "height", QString::number( prof.getVideoHeight() ) );
	root.setAttribute( "sar", QString::number( prof.getVideoSAR(), 'e', 17 ) );
	root.setAttribute( "fps", QString::number( prof.getVideoFrameRate(), 'e', 17 ) );
	root.setAttribute( "interlace", QString::number( prof.getVideoInterlaced() ) );
	root.setAttribute( "tff", QString::number( prof.getVideoTopFieldFirst() ) );
	root.setAttribute( "samplerate", QString::number( prof.getAudioSampleRate() ) );
	root.setAttribute( "channels", QString::number( prof.getAudioChannels() ) );
	root.setAttribute( "layout", QString::number( prof.getAudioLayout() ) );
	root.setAttribute( "backup",backupProjectFilename );

	for ( int i = 0; i < sources.count(); ++i )
		writeSource( root, sources[i] );
	writeTracks( root, sampler );
	
	QDomNode proc = document.createProcessingInstruction( "xml","version=\"1.0\" encoding=\"UTF-8\"" );
	document.insertBefore( proc, document.firstChild() );

	QByteArray bytes;
	QTextStream out( &bytes );
	document.save( out, 2 );
	out.flush();
	return bytes;
}



bool ProjectFile::saveProject( QList<Source*> sources, Sampler *sampler, QString filename, QString backupProjectFilename )
{
	QByteArray bytes = content( sources, sampler, backupProjectFilename );

	// the previous file is only replaced once the new one is completely written
	QSaveFile data( filename );
	if ( !data.open( QFile::WriteOnly ) )
		return false;
	data.write( bytes );
	return data.commit();
}



void ProjectFile::writeSource( QDomNode &parent, Source *source )
{
	QDomElement n1 = document.createElement( "Source" );
	parent.appendChild( n1 );
	
	
	Profile prof = source->getDetectedProfile();
	n1.setAttribute( "type", QString::number( source->getType() ) );
	n1.setAttribute( "duration", QString::number( prof.getStreamDuration(), 'e', 17 ) );
	n1.setAttribute( "startTime", QString::number( prof.getStreamStartTime(), 'e', 17 ) );
	if ( prof.hasVideo() ) {
		n1.setAttribute( "fps", QString::number( prof.getVideoFrameRate(), 'e', 17 ) );
		n1.setAttribute( "width", QString::number( prof.getVideoWidth() ) );
		n1.setAttribute( "height", QString::number( prof.getVideoHeight() ) );
		n1.setAttribute( "sar", QString::number( prof.getVideoSAR(), 'e', 17 ) );
		n1.setAttribute( "ilace", QString::number( prof.getVideoInterlaced() ) );
		n1.setAttribute( "tff", QString::number( prof.getVideoTopFieldFirst() ) );
		n1.setAttribute( "csp", QString::number( prof.getVideoColorSpace() ) );
		n1.setAttribute( "cprim", QString::number( prof.getVideoColorPrimaries() ) );
		n1.setAttribute( "fullRange", QString::number( prof.getVideoColorFullRange() ) );
		n1.setAttribute( "chromaloc", QString::number( prof.getVideoChromaLocation() ) );
		n1.setAttribute( "gamma", QString::number( prof.getVideoGammaCurve() ) );
		n1.setAttribute( "vcodec", prof.getVideoCodecName() );
	}
	if ( prof.hasAudio() ) {
		n1.setAttribute( "arate", QString::number( prof.getAudioSampleRate() ) );
		n1.setAttribute( "achannels", QString::number( prof.getAudioChannels() ) );
		n1.setAttribute( "aformat", QString::number( prof.getAudioFormat() ) );
		n1.setAttribute( "alayout", QString::number( prof.getAudioLayout() ) );
		n1.setAttribute( "acodec", prof.getAudioCodecName() );
		n1.setAttribute( "layoutName", prof.getAudioLayoutName() );
	}

	const Profile &used = source->getProfile();
	int forced = used.getVideoForced();
	if ( forced & Profile::FORCE_SAR )
		n1.setAttribute( "o_sar", QString::number( used.getVideoSAR(), 'e', 17 ) );
	if ( forced & Profile::FORCE_INTERLACE )
		n1.setAttribute( "o_ilace", !used.getVideoInterlaced() ? 0 : (used.getVideoTopFieldFirst() ? 1 : 2) );
	if ( forced & Profile::FORCE_COLORSPACE )
		n1.setAttribute( "o_csp", used.getVideoColorSpace() );
	if ( forced & Profile::FORCE_PRIMARIES )
		n1.setAttribute( "o_cprim", used.getVideoColorPrimaries() );
	if ( forced & Profile::FORCE_GAMMA )
		n1.setAttribute( "o_gamma", used.getVideoGammaCurve() );
	if ( forced & Profile::FORCE_RANGE )
		n1.setAttribute( "o_range", used.getVideoColorFullRange() ? 1 : 0 );

	if ( source->isTrimmed() ) {
		n1.setAttribute( "in", QString::number( source->getInPoint(), 'e', 17 ) );
		n1.setAttribute( "out", QString::number( source->getOutPoint(), 'e', 17 ) );
	}

	XMLizer::createText( document, n1, "Name", source->getFileName() );
	XMLizer::createInt64( document, n1, "Size", source->getSize() );
	
	for ( int i = 0; i < source->videoFilters.count(); ++i )
		XMLizer::writeFilter( document, n1, false, source->videoFilters.at( i ) );
	
	for ( int i = 0; i < source->audioFilters.count(); ++i )
		XMLizer::writeFilter( document, n1, true, source->audioFilters.at( i ) );
}



void ProjectFile::writeTracks( QDomNode &parent, Sampler *sampler )
{
	QList<Scene*> list = sampler->getSceneList();
	for ( int j = 0; j < list.count(); ++j ) {
		QDomElement n = document.createElement( "Scene" );
		parent.appendChild( n );
		Scene *scene = list[j];
		if ( !scene->name().isEmpty() )
			n.setAttribute( "name", scene->name() );
		// what the clips showing it name; made now if it has none
		scene->source();
		n.setAttribute( "id", scene->id() );
		if ( scene->getZoneIn() >= 0 )
			n.setAttribute( "zoneIn", QString::number( scene->getZoneIn(), 'e', 17 ) );
		if ( scene->getZoneOut() >= 0 )
			n.setAttribute( "zoneOut", QString::number( scene->getZoneOut(), 'e', 17 ) );
		for ( int i = 0; i < scene->tracks.count(); ++i ) {
			QDomElement n1 = document.createElement( "Track" + QString::number( i ) );
			n.appendChild( n1 );
			Track *track = scene->tracks.at(i);
			if ( track->audioMuted() )
				n1.setAttribute( "audioMuted", 1 );
			if ( track->videoMuted() )
				n1.setAttribute( "videoMuted", 1 );
			for ( int j = 0; j < track->clipCount(); ++j )
				XMLizer::writeClip( document, n1, track->clipAt( j ) );
		}
	}
}
