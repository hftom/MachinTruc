#ifndef FILTER_H
#define FILTER_H

#include <QMutex>
#include <QString>
#include <QList>
#include <QSharedPointer>
#include <QPointF>
#include <QSizeF>

#include "parameter.h"



class FilterTransform
{
public:
	enum TransformType{ NERATIO = 1, SCALE = 2, TRANSLATE = 4, ROTATE = 8 };
	// not a transform: flag of Frame::glOVD telling that width and height can be changed apart
	// DIM, not a transform either: darken what is outside of the frame
	// POINTER, neither: a point (Frame::glOVDPoint, in the space of the rectangle) which has its own handle, like the one of a bubble
	enum { STRETCH = 16, DIM = 32, POINTER = 64 };
	FilterTransform( int type, double val1, double val2 = 0 )
		: transformType( type ),
		v1( val1 ),
		v2( val2 )
	{}
	
	int transformType;
	double v1, v2;
};



class Filter : public QObject // for easier translations
{
public:
	enum snapType{ SNAPALL, SNAPNONE, SNAPSTART, SNAPEND };

	Filter( QString id, QString name );
	virtual ~Filter();
	
	virtual QList<Parameter*> getParameters() { return parameters; }
	void splitParameters( Filter *second, double posPts );
	// A change of the frame rate of the project: the keys of the animations keep their time from the start of the effect, moved
	// to the nearest frame of the new rate. The first and last keys stay the first and last frames. Keys which fall on the same frame
	// are merged (the later one stays). Without apply nothing is changed, the result is only counted.
	struct AnimationRemap {
		AnimationRemap() : moved( 0 ), merged( 0 ) {}
		int moved, merged;
	};
	AnimationRemap remapAnimations( double oldFrameDuration, double oldLength, double newFrameDuration, double newLength, double newStart, bool apply );
	void duplicateFilter( QSharedPointer<Filter> f );

	virtual void setPosition( double p ) { posInTrack = p; }
	virtual double getPosition() { return posInTrack; }
	virtual void setPositionOffset( double p ) { posOffset = p; }
	virtual double getPositionOffset() { return posOffset; }
	virtual void setLength( double len ) { length = len; }
	virtual double getLength() { return length; }
	int getSnap() { return snap; }
	void setSnap( int s ) { snap = s; }
	
	virtual QString getFilterName() { return filterName; }
	QString getIdentifier() { return identifier; }
	
	virtual void ovdUpdate( QString /*type*/, QVariant /*val*/ ) {}
	void enableOVD( bool b ) { showOVD = b; }
	// size in pixels the overlay translations are relative to (the offset parameters are percents of it); empty until a frame is processed
	QSizeF getOvdReference() const { return ovdReference; }
	// Duration of a frame of the project: the animations of the parameters go from the first frame of the effect (time 0)
	// to its last frame (time 1), which is a frame before its end.
	static void setFrameDuration( double d ) { frameDuration = d; }
	static double getFrameDuration() { return frameDuration; }
	bool ovdEnabled() { return showOVD; }
	// a disabled effect stays on its clip, changing neither the picture nor the sound
	void setBypassed( bool b ) { bypassed = b; }
	bool isBypassed() const { return bypassed; }

protected:
	QSizeF ovdReference;
	Parameter* addParameter( QString id, QString name, int type, QVariant def, QVariant min, QVariant max, bool keyframeable, const QString &suffix = QString() );
	Parameter* addBooleanParameter( QString id, QString name, QVariant def );
	void prependLastParameter();
	void removeParameters( QList<Parameter*> *params );
	// out of the list of the filter, but not deleted: the one who calls keeps them
	void detachParameters( const QList<Parameter*> &params );
	// a parameter taken out by detachParameters, back at the end of the list
	void adoptParameter( Parameter *param );

	// The way the move of a transition is eased, for those which move by a hidden animation: it is smooth (the cosine) by
	// default, or linear, or slow at the start, or slow at the end. It is added last, to be shown with the other parameters.
	Parameter* addCurveParameter();
	// what the choice makes of a progress from 0 to 1
	double ease( double x );

	QVariant getParamValue( Parameter *param, double pts = 0 );
	double getNormalizedTime( double pts );
	double getAnimationTime( double pts );
	
private:
	static double frameDuration;
	QList<Parameter*> parameters;
	Parameter *curve;
	QString identifier, filterName;
	double posInTrack, length;
	double posOffset;
	int snap;
	bool showOVD;
	bool bypassed;
};



class OVDUpdateMessage
{
public:
	OVDUpdateMessage() {};
	OVDUpdateMessage( QSharedPointer<Filter> f, QString type, QPointF val )
		: filter( f ),
		messageType( type ),
		values( val )
	{}
	
	QSharedPointer<Filter> filter;
	QString messageType;
	QPointF values;	
};
Q_DECLARE_METATYPE( OVDUpdateMessage );

#endif // FILTER_H
