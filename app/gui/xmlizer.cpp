#include <cmath>

#include "xmlizer.h"
#include "vfx/overlaytext.h"



double XMLizer::number( const QString &text, double fallback )
{
	double value = text.toDouble();
	return std::isfinite( value ) ? value : fallback;
}



Clip* XMLizer::readClip( QDomElement &element, QList<Source*> *sourcesList, QList<Source*> *builtin, Scene *scene, bool &readError )
{
	QDomNodeList nodes = element.childNodes();
	
	QString name;
	double posInTrack = 0;
	double startTime = 0;
	double length = 0;
	double speed = 1;
	QList<TimeMap::Key> speedKeys;
	bool okName = false, okPos = false, okStart = false, okLen = false;
	Clip *clip = NULL;
	
	speed = number( element.attribute( "speed" ) );
	if ( speed == 0.0 )
		speed = 1.0;
	// what the speed menu allows
	speed = qBound( -10.0, speed, 10.0 );
	if ( qAbs( speed ) < 0.01 )
		speed = speed < 0 ? -0.01 : 0.01;
	
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "Name" ) {
			name = e.text();
			okName = true;
		}
		else if ( e.tagName() == "PosInTrack" ) {
			posInTrack = e.text().toDouble();
			okPos = true;
		}
		else if ( e.tagName() == "StartTime" ) {
			startTime = e.text().toDouble();
			okStart = true;
		}
		else if ( e.tagName() == "Length" ) {
			length = e.text().toDouble();
			okLen = true;
		}
		else if ( e.tagName() == "SpeedKeys" ) {
			// a speed which changes along the clip
			for ( QDomElement k = e.firstChildElement( "Key" ); !k.isNull(); k = k.nextSiblingElement( "Key" ) ) {
				double time = number( k.attribute( "time" ), -1 ), keySpeed = number( k.attribute( "speed" ), -1 );
				if ( time < 0 || keySpeed <= 0 )
					continue;
				speedKeys << TimeMap::Key( time, qBound( TimeMap::MINSPEED, keySpeed, 10.0 ) );
			}
		}
	}

	// backward compatibility
	if (name == "Blank") {
		name = "GLSL_Blank";
	}
	
	if ( !( okName && okPos && okStart && okLen ) ) {
		readError = true;
		return clip;
	}
	// not a clip which can be placed: nothing is made of it
	if ( !std::isfinite( posInTrack ) || posInTrack < 0 || !std::isfinite( startTime ) || !std::isfinite( length ) || length <= 0 ) {
		readError = true;
		return clip;
	}
	
	// check if source exists and create clip
	for ( int i = 0; i < sourcesList->count(); ++i ) {
		if ( sourcesList->at(i)->getFileName() == name ) {
			clip = scene->createClip( sourcesList->at(i), posInTrack, startTime, length );
			break;
		}
	}
	if ( !clip ) {
		for ( int i = 0; i < builtin->count(); ++i ) {
			if ( builtin->at(i)->getFileName() == name ) {
				clip = scene->createClip( builtin->at(i), posInTrack, startTime, length );
				break;
			}
		}
	}
	
	if ( !clip ) {
		readError = true;
		return clip;
	}
	
	// a timeline is not shown at another speed
	clip->setSpeed( clip->getSource()->getType() == InputBase::TIMELINE ? 1.0 : speed );
	if ( speedKeys.count() >= 2 && clip->getSource()->getType() != InputBase::TIMELINE ) {
		// the speed attribute only says which way: the speed is in the keys
		clip->setSpeed( speed < 0 ? -1.0 : 1.0 );
		TimeMap map;
		map.setKeys( speedKeys );
		clip->setTimeMap( map );
	}
	clip->setAudioMuted( element.attribute( "audioMuted" ).toInt() != 0 );
	clip->setVideoMuted( element.attribute( "videoMuted" ).toInt() != 0 );
	clip->setSpeedBlend( element.attribute( "speedBlend" ).toInt() != 0 );
	clip->setSpeedFlow( element.attribute( "speedFlow" ).toInt() != 0 );
	
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "VideoFilter" ) {
			QSharedPointer<Filter> f = readFilter( e, false, readError );
			if ( !f.isNull() ) {
				if ( f->getIdentifier() == "GLStabilize" ) {
					GLStabilize *stab = (GLStabilize*)f.data();
					stab->setSource( clip->getSource() );
				}
				clip->videoFilters.append( f.staticCast<GLFilter>() );
			}
		}
		else if ( e.tagName() == "AudioFilter" ) {
			QSharedPointer<Filter> f = readFilter( e, true, readError );
			if ( !f.isNull() )
				clip->audioFilters.append( f.staticCast<AudioFilter>() );
		}
		else if ( e.tagName() == "Transition" ) {
			readTransition( e, clip, readError );
		}
	}
	
	return clip;
}



void XMLizer::readTransition( QDomElement &element, Clip *clip, bool &readError )
{
	QDomNodeList nodes = element.childNodes();
	
	double length = 0;
	bool okLen = false;
	
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;

		if ( e.tagName() == "Length" ) {
			length = e.text().toDouble();
			okLen = true;
		}
	}
	
	if ( !okLen || !std::isfinite( length ) || length < 0 ) {
		readError = true;
		return;
	}
	
	clip->setTransition( length );
		
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "VideoFilter" ) {
			QSharedPointer<Filter> f = readFilter( e, false, readError, true );
			if ( !f.isNull() )
				clip->getTransition()->setVideoFilter( f.staticCast<GLFilter>() );
		}
		else if ( e.tagName() == "AudioFilter" ) {
			QSharedPointer<Filter> f = readFilter( e, true, readError, true );
			if ( !f.isNull() )
				clip->getTransition()->setAudioFilter( f.staticCast<AudioFilter>() );
		}
	}
}




QSharedPointer<Filter> XMLizer::readFilter( QDomElement &element, bool audio, bool &readError, bool transition )
{
	QDomNodeList nodes = element.childNodes();
	
	QString name;
	bool okName = false;
	QSharedPointer<Filter> filter;
	
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "Name" ) {
			name = e.text();
			okName = true;
			break;
		}
	}
	
	if ( !okName ) {
		readError = true;
		return filter;
	}
	
	// the value a parameter had in the file
	auto saved = [&]( const char *id ) {
		for ( int i = 0; i < nodes.count(); ++i ) {
			QDomElement e = nodes.at( i ).toElement();
			if ( e.tagName() == "Parameter" && e.attribute( "name" ) == id )
				return e.attribute( "value" );
		}
		return QString();
	};
	// The title effect, which is gone: the credits and the subtitles are effects of their own, and the other styles are texts.
	int oldStyle = -1;
	if ( !audio && !transition && name == "GLTitle" ) {
		oldStyle = saved( "style" ).toInt();
		name = oldStyle == 4 ? "GLCredits" : ( oldStyle == 5 ? "GLSubtitles" : "GLOverlayText" );
	}

	FilterCollection *fc = FilterCollection::getGlobalInstance();
	if ( transition ) {
		if ( audio ) {
			for ( int i = 0; i < fc->audioTransitions.count(); ++i ) {
				if ( fc->audioTransitions[ i ].identifier == name ) {
					filter = fc->audioTransitions[ i ].create();
					break;
				}
			}
		}
		else {
			for ( int i = 0; i < fc->videoTransitions.count(); ++i ) {
				if ( fc->videoTransitions[ i ].identifier == name ) {
					filter = fc->videoTransitions[ i ].create();
					break;
				}
			}
		}
	}
	else {
		if ( audio ) {
			for ( int i = 0; i < fc->audioFilters.count(); ++i ) {
				if ( fc->audioFilters[ i ].identifier == name ) {
					filter = fc->audioFilters[ i ].create();
					break;
				}
			}	
		}
		else {
			for ( int i = 0; i < fc->videoFilters.count(); ++i ) {
				if ( fc->videoFilters[ i ].identifier == name ) {
					filter = fc->videoFilters[ i ].create();
					break;
				}
			}
			// the text effect which was replaced: read as it was, then made into the new one
			if ( filter.isNull() && name == "GLText" )
				filter = fc->createVideoFilter( name );
		}
	}
	
	if ( filter.isNull() ) {
		readError = true;
		return filter;
	}

	QString shader = "";
	// the text of the shader as it was saved with the project
	QString embedded;
	if ( filter->getIdentifier() == "GLCustom" ) {
		for ( int i = 0; i < nodes.count(); ++i ) {
			QDomElement e = nodes.at( i ).toElement();
			if ( e.isNull() )
				continue;
			if ( e.tagName() == "Parameter" ) {
				readParameter( e, filter );
				if ( e.attribute( "name" ) == "editor" )
					embedded = e.attribute( "source" ).replace( QString::fromUtf8("¶"), "\n" );
			}
		}
		
		QString shaderName = "";
		QList<Parameter*> params = filter->getParameters();
		Parameter *editor = NULL;
		for ( int i = 0; i < params.count(); ++i ) {
			if ( params[ i ]->id == "editor" ) {
				editor = params[ i ];
				// retrieve the shader name
				shaderName = editor->value.toString();
				break;
			}
		}
		
		// get the shader
		shader = ShaderCollection::getGlobalInstance()->getLocalShader( shaderName );
		// gone from the collection: the one saved in the project, and not the default one in silence
		if ( shader.isEmpty() )
			shader = embedded;
		if ( editor && !shader.isEmpty() ) {
			GLCustom *f = (GLCustom*)filter.data();
			// set the shader so that parameters are constructed
			// and will be reparsed in the following loop
			f->setCustomParams( shader );
		}	
	}
	
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "PosInTrack" ) {
			filter->setPosition( number( e.text() ) );
		}
		else if ( e.tagName() == "PosOffset" ) {
			filter->setPositionOffset( number( e.text() ) );
		}
		else if ( e.tagName() == "Length" ) {
			filter->setLength( number( e.text() ) );
		}
		else if ( e.tagName() == "SnapMode" ) {
			filter->setSnap( e.text().toInt() );
		}
		else if ( e.tagName() == "Bypassed" ) {
			filter->setBypassed( e.text().toInt() );
		}
		else if ( e.tagName() == "Parameter" ) {
			readParameter( e, filter );
		}
	}
	
	if ( filter->getIdentifier() == "GLText" )
		filter = GLOverlayText::fromLegacyText( filter.data() );

	// the settings of a text which an animated title had
	if ( oldStyle >= 0 && filter->getIdentifier() == "GLOverlayText" ) {
		auto setValue = [&]( const char *id, const QVariant &value ) {
			foreach ( Parameter *p, filter->getParameters() ) {
				if ( p->id == id )
					p->value = value;
			}
		};
		QString words = saved( "title" ), second = saved( "subtitle" );
		if ( !second.isEmpty() && oldStyle != 6 && oldStyle != 7 )
			words += "\n" + second;
		setValue( "text", words );
		// the old size was a percentage of a usual one
		setValue( "size", oldStyle == 3 ? 12.0 : 6.0 );
		if ( oldStyle == 6 ) {
			setValue( "motion", 1 );
			setValue( "scrollSpeed", saved( "tickerSpeed" ).isEmpty() ? 100.0 : number( saved( "tickerSpeed" ), 100.0 ) );
			setValue( "scrollRepeat", saved( "tickerRepeat" ) != "0" );
		}
		else if ( oldStyle == 7 ) {
			setValue( "content", 1 );
			setValue( "countFrom", number( saved( "counterFrom" ), 0.0 ) );
			setValue( "countTo", number( saved( "counterTo" ), 1000.0 ) );
			setValue( "decimals", saved( "counterDecimals" ).toInt() );
			setValue( "countDuration", number( saved( "counterDuration" ), 2.0 ) );
		}
		// the animations of the old styles are not the ones of the objects
		setValue( "animation", OverlayAnimation::FADE );
	}

	if ( filter->getIdentifier() == "GLCustom" ) {
		// restore the shader that has been overwritten
		// by the preceding loop
		QList<Parameter*> params = filter->getParameters();
		for ( int i = 0; i < params.count(); ++i ) {
			if ( params[ i ]->id == "editor" ) {
				if ( !shader.isEmpty() )
					params[ i ]->value = shader;
				else {
					params[ i ]->value = GLCustom::getDefaultShader();
				}
				break;
			}
		}
	}

	return filter;
}



void XMLizer::readParameter( QDomElement &element, QSharedPointer<Filter> f )
{
	QString type = element.attribute( "type" );
	QString name = element.attribute( "name" );
	QString value = element.attribute( "value" );
	QString hue;
	QString saturation;
	
	// an empty line of text is a value
	if ( type.isEmpty() || name.isEmpty() || (value.isEmpty() && type != "line" && type != "block" && type != "srt") )
		return;
	
	if ( type == "colorwheel" ) {
		hue = element.attribute( "hue" );
		saturation = element.attribute( "saturation" );
		if ( hue.isEmpty() || saturation.isEmpty() )
			return;
	}
	
	// shapes used to be ellipses or rectangles only, chosen with a check box
	if ( name == "shapeRectangle" ) {
		name = "shapeType";
		type = "choice";
	}

	Parameter *p = NULL;
	QList<Parameter*> params = f->getParameters();
	for ( int i = 0; i < params.count(); ++i ) {
		if ( params[ i ]->id == name ) {
			p = params[ i ];
			break;
		}
	}
	
	if ( !p )
		return;
	
	if ( type == "double" ) {
		if ( p->type != Parameter::PDOUBLE || !std::isfinite( value.toDouble() ) )
			return;
		p->value = value.toDouble();
	}
	else if ( type == "inputdouble" ) {
		if ( p->type != Parameter::PINPUTDOUBLE || !std::isfinite( value.toDouble() ) )
			return;
		p->value = value.toDouble();
	}
	else if ( type == "int" ) {
		if ( p->type != Parameter::PINT )
			return;
		p->value = value.toInt();
	}
	else if ( type == "block" ) {
		if ( p->type != Parameter::PTEXTBLOCK )
			return;
		p->value = value.replace( QString::fromUtf8("¶"), "\n" );
	}
	else if ( type == "srt" ) {
		if ( p->type != Parameter::PSRTFILE )
			return;
		p->value = value;
	}
	else if ( type == "line" ) {
		if ( p->type != Parameter::PLINETEXT )
			return;
		p->value = value;
	}
	else if ( type == "font" ) {
		if ( p->type != Parameter::PFONT )
			return;
		p->value = value;
	}
	else if ( type == "choice" ) {
		if ( p->type != Parameter::PCHOICE )
			return;
		p->value = value.toInt();
	}
	else if ( type == "bool" ) {
		if ( p->type != Parameter::PBOOL )
			return;
		p->value = value.toInt();
	}
	else if ( type == "rgb" ) {
		if ( p->type != Parameter::PRGBCOLOR )
			return;
		QColor col;
		col.setNamedColor( value );
		p->value = col;
	}
	else if ( type == "rgba" ) {
		if ( p->type != Parameter::PRGBACOLOR )
			return;
		QStringList sl = value.split( "." );
		if ( sl.count() != 2 )
			return;
		QColor col;
		col.setNamedColor( sl[ 0 ] );
		col.setAlpha( sl[ 1 ].toInt() );
		p->value = col;
	}
	else if ( type == "pickcolor" ) {
		if ( p->type != Parameter::PPICKCOLOR )
			return;
		QColor col;
		col.setNamedColor( value );
		p->value = col;
	}
	// the color of a selection used to be chosen on a color wheel
	else if ( type == "colorwheel" && p->type == Parameter::PPICKCOLOR ) {
		p->value = QColor::fromHsvF( qBound( 0.0, hue.toDouble(), 1.0 ), qBound( 0.0, saturation.toDouble(), 1.0 ), qBound( 0.0, value.toDouble(), 1.0 ) );
	}
	else if ( type == "colorwheel" ) {
		if ( p->type != Parameter::PCOLORWHEEL )
			return;
		QColor col;
		col.setRgbF( hue.toDouble(), saturation.toDouble(), value.toDouble() );
		p->value = col;
	}
	else if ( type == "string" ) {
		if ( p->type != Parameter::PSTRING )
			return;
		p->value = value.replace( QString::fromUtf8("¶"), "\n" );
	}
	else if ( type == "shader" ) {
		if ( p->type != Parameter::PSHADEREDIT )
			return;
		p->value = value;
	}
	else if ( type == "curves" ) {
		if ( p->type != Parameter::PCURVES )
			return;
		p->value = value;
	}
	else if ( type == "filechoice" ) {
		if ( p->type != Parameter::PFILECHOICE )
			return;
		p->value = value;
	}
	else if ( type == "groupcombo" ) {
		if ( p->type != Parameter::PGROUPCOMBO )
			return;
		p->value = value.toInt();
	}
	
	p->graph.keys.clear();
		
	QDomNodeList nodes = element.childNodes();
	for ( int i = 0; i < nodes.count(); ++i ) {
		QDomElement e = nodes.at( i ).toElement();
		if ( e.isNull() )
			continue;
		
		if ( e.tagName() == "Key" ) {
			QString ktype = e.attribute( "type" );
			QString kposition = e.attribute( "position" );
			QString kvalue = e.attribute( "value" );
			
			if ( ktype.isEmpty() || kposition.isEmpty() || kvalue.isEmpty() )
				continue;
			
			int animType = AnimationKey::LINEAR;
			if ( ktype == "constant" )
				animType = AnimationKey::CONSTANT;
			if ( ktype == "curve" )
				animType = AnimationKey::CURVE;
			if ( ktype == "easein" )
				animType = AnimationKey::EASEIN;
			if ( ktype == "easeout" )
				animType = AnimationKey::EASEOUT;
			
			double x = kposition.toDouble();
			if ( x > 1 || x < 0 )
				continue;
			double y = kvalue.toDouble();
			if ( y > p->max.toDouble() || y < p->min.toDouble() )
				continue;
			
			int j;
			for ( j = 0; j < p->graph.keys.count(); ++j ) {
				if ( x < p->graph.keys[ j ].x )
					break;
			}
			p->graph.keys.insert( j, AnimationKey( animType, x, p->getNormalizedKeyValue( y ) ) );
		}
	}
}



void XMLizer::writeClip( QDomDocument &document, QDomNode &parent, Clip *clip )
{
	QDomElement n1 = document.createElement( "Clip" );
	parent.appendChild( n1 );

	if ( clip->getSpeed() != 1.0 )
		n1.setAttribute( "speed", QString::number( clip->getSpeed(), 'e', 17 ) );
	if ( !clip->getTimeMap().isConstant() ) {
		QDomElement keys = document.createElement( "SpeedKeys" );
		n1.appendChild( keys );
		foreach ( const TimeMap::Key &key, clip->getTimeMap().keyList() ) {
			QDomElement k = document.createElement( "Key" );
			k.setAttribute( "time", QString::number( key.time, 'e', 17 ) );
			k.setAttribute( "speed", QString::number( key.speed, 'e', 17 ) );
			keys.appendChild( k );
		}
	}
	if ( clip->speedBlend() )
		n1.setAttribute( "speedBlend", 1 );
	if ( clip->speedFlow() )
		n1.setAttribute( "speedFlow", 1 );
	if ( clip->audioMuted() )
		n1.setAttribute( "audioMuted", 1 );
	if ( clip->videoMuted() )
		n1.setAttribute( "videoMuted", 1 );
	XMLizer::createText( document, n1, "Name", clip->sourcePath() );
	XMLizer::createDouble( document, n1, "PosInTrack", clip->position() );
	XMLizer::createDouble( document, n1, "StartTime", clip->start() );
	XMLizer::createDouble( document, n1, "Length", clip->length() );
	
	for ( int i = 0; i < clip->videoFilters.count(); ++i )
		XMLizer::writeFilter( document, n1, false, clip->videoFilters.at( i ) );
	
	for ( int i = 0; i < clip->audioFilters.count(); ++i )
		XMLizer::writeFilter( document, n1, true, clip->audioFilters.at( i ) );
	
	Transition *trans = clip->getTransition();
	if ( trans ) {
		QDomElement t = document.createElement( "Transition" );
		n1.appendChild( t );
		
		XMLizer::createDouble( document, t, "PosInTrack", trans->position() );
		XMLizer::createDouble( document, t, "Length", trans->length() );
		if ( !trans->getVideoFilter().isNull() )
			XMLizer::writeFilter( document, t, false, trans->getVideoFilter() );
		if ( !trans->getAudioFilter().isNull() )
			XMLizer::writeFilter( document, t, true, trans->getAudioFilter() );
	}
}



void XMLizer::writeFilter( QDomDocument &document, QDomNode &parent, bool audio, QSharedPointer<Filter> f )
{
	QString s = audio ? "AudioFilter" : "VideoFilter";
	QDomElement n1 = document.createElement( s );
	parent.appendChild( n1 );

	createText( document, n1, "Name", f->getIdentifier() );
	createDouble( document, n1, "PosInTrack", f->getPosition() );
	if ( f->getPositionOffset() > 0 )
		createDouble( document, n1, "PosOffset", f->getPositionOffset() );
	createDouble( document, n1, "Length", f->getLength() );
	createInt( document, n1, "SnapMode", f->getSnap() );
	if ( f->isBypassed() )
		createInt( document, n1, "Bypassed", 1 );
	
	QList<Parameter*> params = f->getParameters();
	for ( int i = 0; i < params.count(); ++i ) {
		Parameter *p = params[i];
		QDomElement pel = document.createElement( "Parameter" );
		n1.appendChild( pel );
		pel.setAttribute( "name", p->id );
		switch ( p->type ) {
			case Parameter::PDOUBLE: {
				pel.setAttribute( "type", "double" );
				pel.setAttribute( "value", QString::number( p->value.toDouble(), 'e', 17 ) );
				break;
			}
			case Parameter::PINPUTDOUBLE: {
				pel.setAttribute( "type", "inputdouble" );
				pel.setAttribute( "value", QString::number( p->value.toDouble(), 'e', 17 ) );
				break;
			}
			case Parameter::PINT: {
				pel.setAttribute( "type", "int" );
				pel.setAttribute( "value", QString::number( p->value.toInt() ) );
				break;
			}
			case Parameter::PBOOL: {
				pel.setAttribute( "type", "bool" );
				pel.setAttribute( "value", QString::number( p->value.toInt() ) );
				break;
			}
			case Parameter::PRGBCOLOR: {
				pel.setAttribute( "type", "rgb" );
				pel.setAttribute( "value", p->value.value<QColor>().name() );
				break;
			}
			case Parameter::PRGBACOLOR: {
				QColor col = p->value.value<QColor>();
				pel.setAttribute( "type", "rgba" );
				pel.setAttribute( "value", col.name() + "." + QString::number( col.alpha() ) );
				break;
			}
			case Parameter::PCOLORWHEEL: {
				QColor col = p->value.value<QColor>();
				pel.setAttribute( "type", "colorwheel" );
				pel.setAttribute( "value", QString::number( col.blueF(), 'e', 17 ) );
				pel.setAttribute( "hue", QString::number( col.redF(), 'e', 17 ) );
				pel.setAttribute( "saturation", QString::number( col.greenF(), 'e', 17 ) );
				break;
			}
			case Parameter::PSTRING: {
				pel.setAttribute( "type", "string" );
				pel.setAttribute( "value", p->value.toString().replace( "\n", QString::fromUtf8("¶") ) );
				break;
			}
			case Parameter::PSHADEREDIT: {
				pel.setAttribute( "type", "shader" );
				pel.setAttribute( "value", Parameter::getShaderName( p->value.toString() ) );
				// The shader is in the project too: the one of the collection of the shaders may be gone when it is opened again
				pel.setAttribute( "source", p->value.toString().replace( "\n", QString::fromUtf8("¶") ) );
				break;
			}
			case Parameter::PSTATUS: {
				pel.setAttribute( "type", "status" );
				pel.setAttribute( "value", "" );
				break;
			}
			case Parameter::PTEXTBLOCK: {
				pel.setAttribute( "type", "block" );
				pel.setAttribute( "value", p->value.toString().replace( "\n", QString::fromUtf8("¶") ) );
				break;
			}
			case Parameter::PSRTFILE: {
				pel.setAttribute( "type", "srt" );
				pel.setAttribute( "value", p->value.toString() );
				break;
			}
			case Parameter::PLINETEXT: {
				pel.setAttribute( "type", "line" );
				pel.setAttribute( "value", p->value.toString() );
				break;
			}
			case Parameter::PFONT: {
				pel.setAttribute( "type", "font" );
				pel.setAttribute( "value", p->value.toString() );
				break;
			}
			case Parameter::PCHOICE: {
				pel.setAttribute( "type", "choice" );
				pel.setAttribute( "value", QString::number( p->value.toInt() ) );
				break;
			}
			case Parameter::PPICKCOLOR: {
				pel.setAttribute( "type", "pickcolor" );
				pel.setAttribute( "value", p->value.value<QColor>().name() );
				break;
			}
			case Parameter::PCURVES: {
				pel.setAttribute( "type", "curves" );
				pel.setAttribute( "value", p->value.toString() );
				break;
			}
			case Parameter::PFILECHOICE: {
				pel.setAttribute( "type", "filechoice" );
				pel.setAttribute( "value", p->value.toString() );
				break;
			}
			case Parameter::PGROUPCOMBO: {
				pel.setAttribute( "type", "groupcombo" );
				pel.setAttribute( "value", QString::number( p->value.toInt() ) );
				break;
			}
		}
		
		for ( int i = 0; i < p->graph.keys.count(); ++i ) {
			QDomElement ke = document.createElement( "Key" );
			pel.appendChild( ke );
			QString type;
			switch ( p->graph.keys[i].keyType ) {
				case AnimationKey::CONSTANT: type = "constant"; break;
				case AnimationKey::CURVE: type = "curve"; break;
				case AnimationKey::EASEIN: type = "easein"; break;
				case AnimationKey::EASEOUT: type = "easeout"; break;
				default: type = "linear";
			}
			ke.setAttribute( "type", type );
			ke.setAttribute( "position", QString::number( p->graph.keys[i].x, 'e', 17 ) );
			ke.setAttribute( "value", QString::number( p->getUnnormalizedKeyValue( i ), 'e', 17 ) );
		}
	}
}



void XMLizer::createText( QDomDocument &document, QDomNode &parent, QString name, QString val )
{
	QDomElement e = document.createElement( name );
	QDomText t = document.createTextNode( val );
	e.appendChild( t );
	parent.appendChild( e );
}



void XMLizer::createInt( QDomDocument &document, QDomNode &parent, QString name, int val )
{
	QDomElement e = document.createElement( name );
	QDomText t = document.createTextNode( QString::number( val ) );
	e.appendChild( t );
	parent.appendChild( e );
}



void XMLizer::createInt64( QDomDocument &document, QDomNode &parent, QString name, qint64 val )
{
	QDomElement e = document.createElement( name );
	QDomText t = document.createTextNode( QString::number( val ) );
	e.appendChild( t );
	parent.appendChild( e );
}



void XMLizer::createDouble( QDomDocument &document, QDomNode &parent, QString name, double val )
{
	QDomElement e = document.createElement( name );
	QDomText t = document.createTextNode( QString::number( val, 'e', 17 ) );
	e.appendChild( t );
	parent.appendChild( e );
}
