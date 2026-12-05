#include <QColor>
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



QList< QSharedPointer<GLFilter> > noDemoFilters( const QString &message )
{
	Values dark;
	dark << with( "brightness", 0.35 );
	Values text;
	text << with( "editor", QString( "Sans,12,-1,5,75,0,0,0,0,0|56|1|0|#ffffff.255|#000000.0|2|0|#000000.255|0|50|50\n%1" ).arg( message ) );

	QList< QSharedPointer<GLFilter> > list;
	list << make( "GLContrast", dark, 0, DEMOLENGTH ) << make( "GLText", text, 0, DEMOLENGTH );
	list.removeAll( QSharedPointer<GLFilter>() );
	return list;
}



QList< QSharedPointer<GLFilter> > demoFilters( const QString &id )
{
	// a still picture shows nothing of them, or they need something else than it
	if ( id == "GLStabilize" || id == "GLCustom" || id == "GLChromaKey" )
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
	else if ( id == "GLText" || id == "GLVideoText" )
		v << with( "editor", QVariant( QString( "Sans,12,-1,5,75,0,0,0,0,0|%1|1|0|#ffffff.255|#000000.0|1|%2|#000000.255|0|50|50\n%3" )
			.arg( id == "GLText" ? 200 : 420 ).arg( id == "GLText" ? 10 : 0 ).arg( id == "GLText" ? "Text" : "VIDEO" ) ) );
	else if ( id == "GLFlames" )
		v << with( "height", QVariant( 40.0 ) ) << with( "intensity", QVariant( 2.0 ) ) << with( "fromBottom", QVariant( 1 ) );
	else if ( id == "GLBorder" )
		v << with( "borderSize", QVariant( 5.0 ) );
	else if ( id == "GLHandDrawing" )
		v << with( "size", QVariant( 12 ) );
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
	else if ( id == "GLTitle" || id == "GLPanZoom" )
		list << make( id, v, 0, DEMOLENGTH );
	else if ( id == "GLDropShadow" ) {
		Values shadow;
		shadow << with( "xOffset", QVariant( 4.0 ) ) << with( "yOffset", QVariant( 6.0 ) )
			<< with( "opacity", QVariant( 0.9 ) ) << with( "blur", QVariant( 1.5 ) );
		// a shadow of black would not be seen on black
		Values back;
		back << with( "color", QVariant( QColor( 200, 200, 200 ) ) );
		list << make( "GLSize", smaller, 0, DEMOLENGTH ) << make( id, shadow ) << make( "GLBackgroundColor", back, 0, DEMOLENGTH );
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
	pending( false )
{
}



void DemoLoop::shown( double pts )
{
	if ( !running || pending || pts < DEMOLENGTH - 2.5 * sampler->previewFrameDuration() )
		return;
	// Later: the position is told while the picture shown is locked, and playing
	// again needs it.
	pending = true;
	QTimer::singleShot( 0, this, [this](){ restart(); } );
}



void DemoLoop::restart()
{
	if ( running ) {
		sampler->slideSeek( 0 );
		// the seek lets events in, which may have stopped the demonstration
		if ( running ) {
			sampler->play( true );
			if ( restarted )
				restarted();
		}
	}
	pending = false;
}
