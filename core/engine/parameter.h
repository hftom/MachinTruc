#ifndef PARAMETER_H
#define PARAMETER_H

#include <QVariant>
#include <QColor>



class AnimationKey
{
public:
	// CURVE is the ease in/out (cosine)
	enum type{ CONSTANT, LINEAR, CURVE, EASEIN, EASEOUT };
	
	AnimationKey( int typeKey, double position, double value );
	// value between two keys of this type, x in 0..1 from the first key to the second one
	static double interpolate( int keyType, double y1, double y2, double x );
	
	double x, y;
	int keyType;
};



class Parameter;

// A change of the animation graph of a parameter, for the undo
class AnimationChange
{
public:
	Parameter *param;
	QList<AnimationKey> oldKeys, newKeys;
};



class AnimationGraph
{
public:
	double valueAt( double time );

	QList<AnimationKey> keys;
};



class ParamLayout
{
public:
	ParamLayout() : row(-1), column(-1), rowSpan(1), columnSpan(1) {}
	void setLayout( int r, int c, int rs, int cs ) {
		row = r;
		column = c;
		rowSpan = rs;
		columnSpan = cs;
	}
	void setLayout( int r, int c ) {
		row = r;
		column = c;
	}
	
	int row, column, rowSpan, columnSpan;
};



class Parameter
{
public:
	enum ParameterType{ PDOUBLE, PINT, PBOOL, PRGBCOLOR, PRGBACOLOR, PCOLORWHEEL, PSTRING, PINPUTDOUBLE, PSHADEREDIT, PSTATUS, PGROUPCOMBO, PGROUPITEM, PFILECHOICE, PANALYSIS, PCURVES, PPICKCOLOR, PCHOICE, PLINETEXT, PFONT, PTEXTBLOCK, PSRTFILE };
	
	double getUnnormalizedKeyValue( int keyIndex );	
	double getNormalizedKeyValue( double val );
	double getUnnormalizedValue( double normalized );
	
	static QList<Parameter> parseShaderParams( QString shader, int &faultyLine );
	static QString getShaderName( QString shader );

	// unique per filter
	// the following ids are reserved for OVD: xOffset, yOffset, sizePercent
	QString id;
	QString name; // UI name
	int type;
	QVariant min;
	QVariant defValue;
	QVariant max;
	bool keyframeable;
	bool hidden; // only an UI flag
	QString suffix;
	// shown as a tip on the widget, when not empty
	QString help;
	
	QVariant value;
	AnimationGraph graph;
	
	ParamLayout layout;

	// when set, only shown while the parameter with this id has one of these values
	QString dependsOn;
	QList<int> shownFor;
};

#endif // PARAMETER_H
