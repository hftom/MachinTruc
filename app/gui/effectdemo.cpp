#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPair>
#include <QTimer>
#include <QVariant>

#include "engine/filtercollection.h"
#include "engine/sampler.h"
#include "engine/util.h"
#include "effectdemo.h"



namespace {

typedef QList< QPair<const char*, QVariant> > Values;

// a setting of a parameter
QPair<const char*, QVariant> with( const char *id, const QVariant &value )
{
	return QPair<const char*, QVariant>( id, value );
}

QSharedPointer<GLFilter> make( const QString &identifier, const Values &values = Values(),
	double from = DEMOBEFORE, double length = DEMOLENGTH - DEMOBEFORE )
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( identifier );
	if ( f.isNull() )
		return QSharedPointer<GLFilter>();
	f->setPosition( 0 );
	f->setPositionOffset( from );
	f->setLength( length );
	foreach ( Parameter *p, f->getParameters() ) {
		for ( int i = 0; i < values.count(); ++i ) {
			if ( p->id == values[i].first )
				p->value = values[i].second;
		}
	}
	return f.staticCast<GLFilter>();
}

// a color wheel is held as hue, saturation and value in the channels of a color
QVariant wheel( double h, double s, double v )
{
	return QColor::fromRgbF( h, s, v );
}

}



bool soundDemo( const QString &id, SoundDemo &demo )
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createAudioFilter( id );
	if ( f.isNull() )
		return false;

	demo.voice = "voice.m4a";
	demo.music = QString();
	demo.part = 7.2 * MICROSECOND;
	Values v;
	if ( id == "AudioVolume" )
		v << with( "volume", 0.3 );
	else if ( id == "AudioCompressor" ) {
		// the end of the sentence is much softer than its start
		demo.voice = "voice_uneven.m4a";
		v << with( "threshold", -30.0 ) << with( "ratio", 8.0 ) << with( "gain", 12.0 );
	}
	else if ( id == "AudioEqualizer" )
		v << with( "lowCut", 300.0 ) << with( "low", -12.0 ) << with( "mid", 9.0 ) << with( "midFreq", 2500.0 ) << with( "high", 8.0 );
	else if ( id == "AudioNormalize" ) {
		demo.voice = "voice_quiet.m4a";
		v << with( "target", -18.0 );
	}
	else if ( id == "AudioDenoise" ) {
		// a second of noise alone before the sentence
		demo.voice = "voice_noisy.m4a";
		demo.part = 8.2 * MICROSECOND;
		v << with( "amount", 30.0 ) << with( "strength", 2.0 );
	}
	else if ( id == "AudioGate" ) {
		// the noise of the second before the sentence, and between its words
		demo.voice = "voice_noisy.m4a";
		demo.part = 8.2 * MICROSECOND;
		v << with( "threshold", -20.0 ) << with( "reduction", 50.0 );
	}
	else if ( id == "AudioPassFilter" )
		v << with( "lowCut", 400.0 ) << with( "highCut", 3000.0 ) << with( "slope", 1 );
	else if ( id == "AudioHum" )
		demo.voice = "voice_hum.m4a";
	else if ( id == "AudioDeEsser" ) {
		demo.voice = "voice_sharp.m4a";
		v << with( "threshold", -35.0 ) << with( "amount", 14.0 );
	}
	else if ( id == "AudioPeakLimiter" )
		v << with( "gain", 14.0 ) << with( "ceiling", -6.0 );
	else if ( id == "AudioPan" )
		v << with( "pan", 100.0 );
	else if ( id == "AudioReverb" )
		v << with( "room", 80.0 ) << with( "mix", 40.0 );
	else if ( id == "AudioModulation" )
		v << with( "mode", 1 ) << with( "rate", 0.3 ) << with( "depth", 100.0 ) << with( "mix", 100.0 );
	else if ( id == "AudioDistortion" )
		v << with( "drive", 20.0 );
	else if ( id == "AudioDucker" ) {
		demo.voice = "voice_gaps.m4a";
		demo.music = "music.m4a";
		demo.part = 11 * MICROSECOND;
		v << with( "amount", 18.0 );
	}

	double from = demo.part, length = demo.part;
	if ( id == "AudioFadeIn" || id == "AudioFadeOut" ) {
		length = 3 * MICROSECOND;
		if ( id == "AudioFadeOut" )
			from = 2 * demo.part - length;
	}

	f->setPosition( 0 );
	f->setPositionOffset( from );
	f->setLength( length );
	foreach ( Parameter *p, f->getParameters() ) {
		for ( int i = 0; i < v.count(); ++i ) {
			if ( p->id == v[i].first )
				p->value = v[i].second;
		}
	}
	demo.filters = QList< QSharedPointer<AudioFilter> >() << f.staticCast<AudioFilter>();
	return true;
}



QList< QSharedPointer<GLFilter> > soundDemoTexts( const QString &without, const QString &withIt, double part )
{
	// the text of the sound without the effect, then with it
	auto settings = [&]( const QString &text, const QColor &color ) {
		Values v;
		v << with( "text", text ) << with( "size", 6.5 ) << with( "textColor", color ) << with( "yOffset", 36.0 )
			<< with( "outline", 3.0 ) << with( "outlineColor", QColor( 0, 0, 0 ) );
		return v;
	};
	QList< QSharedPointer<GLFilter> > list;
	list << make( "GLOverlayText", settings( without, QColor( 255, 255, 255 ) ), 0, part )
		<< make( "GLOverlayText", settings( withIt, QColor( 255, 208, 0 ) ), part, part );
	list.removeAll( QSharedPointer<GLFilter>() );
	return list;
}



QString demoFile( const QString &name )
{
	// ffmpeg cannot read the resources
	QDir dir( QDir::homePath() + "/" + MACHINTRUC_DIR + "/demo" );
	dir.mkpath( "." );
	QString resource = ":/images/demo/" + name, path = dir.filePath( name );
	if ( QFileInfo( path ).size() != QFileInfo( resource ).size() ) {
		QFile::remove( path );
		if ( !QFile::copy( resource, path ) )
			return QString();
		QFile::setPermissions( path, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther );
	}
	return path;
}



QList< QSharedPointer<GLFilter> > noDemoFilters( const QString &message )
{
	Values dark;
	dark << with( "brightness", 0.35 );
	Values text;
	text << with( "text", message ) << with( "size", 5.5 ) << with( "outline", 3.0 ) << with( "outlineColor", QColor( 0, 0, 0 ) );

	QList< QSharedPointer<GLFilter> > list;
	list << make( "GLContrast", dark, 0, DEMOLENGTH ) << make( "GLOverlayText", text, 0, DEMOLENGTH );
	list.removeAll( QSharedPointer<GLFilter>() );
	return list;
}



QList< QSharedPointer<GLFilter> > demoFilters( const QString &id )
{
	// a still picture shows nothing of them, or they need something else than it
	if ( id == "GLStabilize" || id == "GLCustom" || id == "GLChromaKey" || id == "GLSubtitles" )
		return QList< QSharedPointer<GLFilter> >();

	QList< QSharedPointer<GLFilter> > list;
	Values v;
	// the picture smaller, for what is seen around it
	Values smaller;
	smaller << with( "sizePercent", QVariant( 62.0 ) );

	if ( id == "GLSaturation" )
		v << with( "saturation", QVariant( 0.0 ) );
	else if ( id == "GLContrast" )
		v << with( "contrast", QVariant( 0.28 ) );
	else if ( id == "GLWhiteBalance" )
		v << with( "temperature", QVariant( 3200 ) );
	else if ( id == "GLLiftGammaGain" )
		v << with( "lift", wheel( 0.60, 0.8, 0.17 ) ) << with( "gain", wheel( 0.07, 0.55, 0.29 ) );
	else if ( id == "GLCurves" )
		v << with( "curves", QVariant( "0,0;0.25,0.12;0.75,0.9;1,1|0,0;0.5,0.38;1,1|0,0;1,1|0,0.18;0.5,0.62;1,0.85|0,0;1,1" ) );
	else if ( id == "GLLut" )
		v << with( "table", QVariant( "builtin:sepia" ) );
	else if ( id == "GLBlur" )
		v << with( "amount", QVariant( 2.0 ) );
	else if ( id == "GLLensBlur" )
		v << with( "amount", QVariant( 2.5 ) ) << with( "highlights", QVariant( 1.0 ) ) << with( "blades", QVariant( 2 ) );
	else if ( id == "GLSharpen" )
		v << with( "amount", QVariant( 2.0 ) ) << with( "blur", QVariant( 0.35 ) );
	else if ( id == "GLDiffusion" )
		v << with( "mixAmount", QVariant( 1.0 ) ) << with( "blurRadius", QVariant( 1.5 ) );
	else if ( id == "GLGlow" )
		v << with( "glow", QVariant( 3.0 ) ) << with( "blur", QVariant( 3.0 ) ) << with( "highlight", QVariant( 0.3 ) );
	else if ( id == "GLSize" )
		v << with( "sizePercent", QVariant( 62.0 ) ) << with( "rotateAngle", QVariant( 12.0 ) );
	else if ( id == "GLDistort" )
		v << with( "ratio", QVariant( 1.8 ) );
	else if ( id == "GLCrop" )
		v << with( "left", QVariant( 20.0 ) ) << with( "right", QVariant( 20.0 ) )
			<< with( "top", QVariant( 8.0 ) ) << with( "bottom", QVariant( 18.0 ) );
	else if ( id == "GLVignette" )
		v << with( "radius", QVariant( 1.05 ) ) << with( "softness", QVariant( 0.55 ) );
	else if ( id == "GLRainOnGlass" )
		v << with( "amount", QVariant( 0.75 ) ) << with( "droplets", QVariant( 0.7 ) );
	else if ( id == "GLSnow" )
		v << with( "amount", QVariant( 0.7 ) );
	else if ( id == "GLOldFilm" )
		v << with( "grain", QVariant( 0.7 ) ) << with( "scratches", QVariant( 0.8 ) ) << with( "dust", QVariant( 0.8 ) );
	else if ( id == "GLVideoText" )
		v << with( "editor", QVariant( QString( "Sans,12,-1,5,75,0,0,0,0,0|420|1|0|#ffffff.255|#000000.0|1|0|#000000.255|0|50|50\nVIDEO" ) ) );
	else if ( id == "GLOverlayText" )
		// a title which comes out of its box, letter by letter
		v << with( "text", QVariant( QString( "Text" ) ) ) << with( "size", QVariant( 14.0 ) ) << with( "reveal", QVariant( 2 ) )
			<< with( "boxColor", QVariant( QColor( 205, 30, 40 ) ) );
	else if ( id == "GLShape" )
		// a bubble which slides in
		v << with( "shape", QVariant( 7 ) ) << with( "animation", QVariant( 3 ) ) << with( "yOffset", QVariant( 15.0 ) ) << with( "width", QVariant( 40.0 ) )
			<< with( "height", QVariant( 22.0 ) );
	else if ( id == "GLFlames" )
		// the default settings, but from the bottom: nothing else has an outline
		v << with( "fromBottom", 1 );
	else if ( id == "GLBorder" )
		v << with( "borderSize", QVariant( 5.0 ) );
	else if ( id == "GLSoftBorder" )
		v << with( "borderSize", QVariant( 18.0 ) );
	else if ( id == "GLOpacity" )
		v << with( "factor", QVariant( 0.35 ) );
	else if ( id == "GLCut" )
		v << with( "selectionMode", QVariant( 2 ) ) << with( "sizePercent", QVariant( 150.0 ) );
	else if ( id == "GLDefish" )
		v << with( "amount", QVariant( 4.0 ) );
	else if ( id == "GLPixelize" )
		v << with( "pixelSize", QVariant( 2.0 ) );
	else if ( id == "GLWater" )
		v << with( "emboss", QVariant( 0.9 ) ) << with( "intensity", QVariant( 4.0 ) ) << with( "frequency", QVariant( 5.0 ) )
			<< with( "delta", QVariant( 110.0 ) ) << with( "intence", QVariant( 4000.0 ) );

	if ( id == "GLFadeIn" )
		list << make( id, v, 0, 2.5 * MICROSECOND );
	else if ( id == "GLFadeOut" )
		list << make( id, v, DEMOLENGTH - 2.5 * MICROSECOND, 2.5 * MICROSECOND );
	else if ( id == "GLCredits" || id == "GLPanZoom" || id == "GLShape" || id == "GLOverlayText" )
		list << make( id, v, 0, DEMOLENGTH );
	else if ( id == "GLDropShadow" ) {
		Values shadow;
		shadow << with( "xOffset", QVariant( 4.0 ) ) << with( "yOffset", QVariant( 6.0 ) )
			<< with( "opacity", QVariant( 0.9 ) ) << with( "blur", QVariant( 1.5 ) );
		list << make( "GLSize", smaller, 0, DEMOLENGTH ) << make( id, shadow );
	}
	else if ( id == "GLBackgroundColor" ) {
		v << with( "color", QVariant( QColor( 40, 110, 235 ) ) );
		list << make( "GLSize", smaller, 0, DEMOLENGTH ) << make( id, v );
	}
	else
		list << make( id, v );

	list.removeAll( QSharedPointer<GLFilter>() );
	return list;
}



DemoLoop::DemoLoop( Sampler *s, QObject *parent )
	: QObject( parent ),
	sampler( s ),
	running( false ),
	pending( false ),
	length( DEMOLENGTH )
{
}



void DemoLoop::shown( double pts )
{
	if ( !running || pending || pts < length - 2.5 * sampler->previewFrameDuration() )
		return;
	// Later: the position is told while the picture shown is locked, and playing
	// again needs it.
	pending = true;
	QTimer::singleShot( 0, this, [this](){ restart(); } );
}



void DemoLoop::restart()
{
	if ( running ) {
		sampler->slideSeek( 0, false );
		// the seek lets events in, which may have stopped the demonstration
		if ( running ) {
			sampler->play( true );
			if ( restarted )
				restarted();
		}
	}
	pending = false;
}
