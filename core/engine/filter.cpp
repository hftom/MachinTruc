#include <math.h>

#include <QDebug>
#include <QCoreApplication>

#include "filter.h"



Filter::Filter( QString id, QString name )
	: curve( NULL ),
	identifier( id ),
	filterName( name ),
	posInTrack( 0 ),
	length( 0 ),
	posOffset( 0 ),
	snap( SNAPALL ),
	showOVD( false ),
	bypassed( false )
{
}



Filter::~Filter()
{
	while ( !parameters.isEmpty() )
		delete parameters.takeFirst();
}



Parameter* Filter::addParameter( QString id, QString name, int type, QVariant def, QVariant min, QVariant max, bool keyframeable, const QString &suffix )
{
	Parameter *param = new Parameter();
	param->id = id;
	param->name = name;
	param->type = type;
	param->defValue = def;
	param->min = min;
	param->max = max;
	param->value = def;
	param->keyframeable = keyframeable;
	param->hidden = false;
	param->suffix = suffix;
	parameters.append( param );
	
	return param;
}



Parameter* Filter::addBooleanParameter( QString id, QString name, QVariant def )
{
	Parameter *param = new Parameter();
	param->id = id;
	param->name = name;
	param->type = Parameter::PBOOL;
	param->defValue = def;
	param->min = 0;
	param->max = 1;
	param->value = def;
	param->keyframeable = false;
	param->hidden = false;
	parameters.append( param );
	
	return param;
}



void Filter::prependLastParameter()
{
	Parameter *p = parameters.takeLast();
	parameters.prepend( p );
}



void Filter::detachParameters( const QList<Parameter*> &params )
{
	for ( int i = 0; i < params.count(); ++i )
		parameters.removeAll( params.at( i ) );
}



void Filter::adoptParameter( Parameter *param )
{
	parameters.append( param );
}



void Filter::removeParameters( QList<Parameter*> *params )
{
	for ( int i = 0; i < params->count(); ++i ) {
		Parameter *p = params->at( i );
		for ( int j = 0; j < parameters.count(); ++j ) {
			if ( parameters.at( j ) == p ) {
				delete parameters.takeAt( j );
				break;
			}
		}
	}
}



double Filter::frameDuration = 1000000.0 / 25.0; // static



double Filter::getNormalizedTime( double pts )
{
	return (pts - (posInTrack + posOffset) ) / length;
}



// Time of the animations: 0 at the first frame of the effect, 1 at its last frame (the effect isn't active at its end),
// so that the first and the last keys are the values shown on those frames.
double Filter::getAnimationTime( double pts )
{
	double span = length - frameDuration;
	if ( span <= 0 )
		return 0;
	return (pts - (posInTrack + posOffset) ) / span;
}



// the key types of the choices of the curve
static const int curveKeyTypes[] = { AnimationKey::CURVE, AnimationKey::LINEAR, AnimationKey::EASEIN, AnimationKey::EASEOUT };

Parameter* Filter::addCurveParameter()
{
	// Filter is not a Q_OBJECT: the context is given
	curve = addParameter( "curve", QCoreApplication::translate( "Curve", "Curve:" ), Parameter::PCHOICE, 0, 0,
		QStringList() << QCoreApplication::translate( "Curve", "Smooth" ) << QCoreApplication::translate( "Curve", "Linear" )
		<< QCoreApplication::translate( "Curve", "Slow start" ) << QCoreApplication::translate( "Curve", "Slow end" ), false );
	return curve;
}



double Filter::ease( double x )
{
	int choice = curve ? qBound( 0, curve->value.toInt(), 3 ) : 0;
	return AnimationKey::interpolate( curveKeyTypes[choice], 0.0, 1.0, qBound( 0.0, x, 1.0 ) );
}



QVariant Filter::getParamValue( Parameter *p, double pts )
{
	if ( !p->graph.keys.count() ) {
		return  p->value;
	}
	
	double range = qAbs( -p->min.toDouble() + p->max.toDouble() );
	if ( curve && p != curve && p->hidden && p->graph.keys.count() > 1 ) {
		// a move of the transition: the choice gives the way it is eased between the keys
		AnimationGraph eased = p->graph;
		int type = curveKeyTypes[ qBound( 0, curve->value.toInt(), 3 ) ];
		for ( int i = 0; i < eased.keys.count(); ++i )
			eased.keys[i].keyType = type;
		return (range * eased.valueAt( getAnimationTime( pts ) )) + p->min.toDouble();
	}
	return (range * p->graph.valueAt( getAnimationTime( pts ) )) + p->min.toDouble();
}



// The animations of an effect cut in two at posPts (from its start): each part goes from its first to its last frame.
void Filter::splitParameters( Filter *second, double posPts )
{
	second->setBypassed( bypassed );
	QList<Parameter*> p_second = second->getParameters();
	QList<Parameter*> params = getParameters();

	// durations from the first to the last frame: whole effect, first part, second part
	double span = qMax( length - frameDuration, 1.0 );
	double span1 = qMax( posPts - frameDuration, 1.0 );
	double span2 = qMax( length - posPts - frameDuration, 1.0 );
	const double eps = 1.0; // microsecond

	for ( int i = 0; i < params.count(); ++i ) {
		p_second[i]->value = params[i]->value;
		AnimationGraph graph = params[i]->graph;
		params[i]->graph.keys.clear();
		if ( !graph.keys.count() )
			continue;

		double endValue = graph.valueAt( span1 / span ); // last frame of the first part
		double splitValue = graph.valueAt( posPts / span ); // first frame of the second part
		int splitType = graph.keys.first().keyType; // interpolation of the segment which is cut
		for ( int j = 0; j < graph.keys.count(); ++j ) {
			double t = graph.keys[j].x * span;
			if ( t < span1 - eps )
				params[i]->graph.keys.append( AnimationKey( graph.keys[j].keyType, t / span1, graph.keys[j].y ) );
			if ( t < posPts - eps )
				splitType = graph.keys[j].keyType;
			else
				p_second[i]->graph.keys.append( AnimationKey( graph.keys[j].keyType, qMax( 0.0, ( t - posPts ) / span2 ), graph.keys[j].y ) );
		}
		if ( p_second[i]->graph.keys.count() && p_second[i]->graph.keys.first().x > 1e-9 )
			p_second[i]->graph.keys.prepend( AnimationKey( splitType, 0.0, splitValue ) );
		if ( params[i]->graph.keys.count() )
			params[i]->graph.keys.append( AnimationKey( params[i]->graph.keys.last().keyType, 1.0, endValue ) );
	}
}



Filter::AnimationRemap Filter::remapAnimations( double oldFrameDuration, double oldLength, double newFrameDuration, double newLength, double newStart, bool apply )
{
	AnimationRemap result;
	double oldSpan = oldLength - oldFrameDuration;
	double newSpan = newLength - newFrameDuration;
	if ( oldSpan <= 0 || newSpan <= 0 || newFrameDuration <= 0 )
		return result;

	const double eps = 1.0; // microsecond
	foreach ( Parameter *p, parameters ) {
		QList<AnimationKey> &keys = p->graph.keys;
		if ( keys.count() < 2 )
			continue;

		QList<AnimationKey> out;
		out.append( keys.first() );
		for ( int i = 1; i < keys.count() - 1; ++i ) {
			// the time from the start of the effect is kept, on the nearest frame
			double t = keys[i].x * oldSpan;
			double snapped = qRound64( ( newStart + t ) / newFrameDuration ) * newFrameDuration - newStart;
			double x = snapped / newSpan;

			if ( snapped <= eps || snapped >= newSpan - eps ) {
				// on the first or last frame, which have their own keys
				++result.merged;
				continue;
			}
			if ( fabs( snapped - t ) > eps )
				++result.moved;
			if ( !out.isEmpty() && x <= out.last().x + 1e-9 && out.count() > 1 ) {
				// same frame as the previous key: the later one stays
				++result.merged;
				out.removeLast();
			}
			out.append( AnimationKey( keys[i].keyType, x, keys[i].y ) );
		}
		out.append( keys.last() );

		if ( apply )
			keys = out;
	}
	return result;
}



void Filter::duplicateFilter( QSharedPointer<Filter> f )
{
	f->setPosition( getPosition() );
	f->setLength( getLength() );
	f->setPositionOffset( getPositionOffset() );
	f->setBypassed( bypassed );
	QList<Parameter*> params = getParameters();
	QList<Parameter*> pf = f->getParameters();
	for ( int i = 0; i < params.count(); ++i ) {
		Parameter *p = params[i];
		Parameter *p1 = pf[i];
		p1->value = p->value;
		// what the new filter has by default is replaced, not added to
		p1->graph.keys.clear();
		for ( int j = 0; j < p->graph.keys.count(); ++j ) {
			p1->graph.keys.append( AnimationKey( p->graph.keys[j].keyType, p->graph.keys[j].x, p->graph.keys[j].y ) );
		}
	}
}
