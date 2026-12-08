#ifndef GLZOOMIN_H
#define GLZOOMIN_H

#include "vfx/glsize.h"



class GLZoomIn : public GLSize
{
	Q_OBJECT
public:
	GLZoomIn( QString id, QString name );
	~GLZoomIn();
	
	// the one of GLSize, for one picture, is not hidden by this one, for two
	using GLSize::process;
	bool process( const QList<Effect*>&, double pts, Frame *first, Frame *second, Profile *p );
	QList<Effect*> getMovitEffects();
	void useMovitEffects( const QList<Effect*> &first, const QList<Effect*> &second );
	QList<Effect*> getMovitEffectsFirst();
	QList<Effect*> getMovitEffectsSecond();
	virtual QString getDescriptor( double pts, Frame *src, Profile *p );
	QString getDescriptorFirst( double pts, Frame *f, Profile *p );
	QString getDescriptorSecond( double pts, Frame *f, Profile *p );
	
private:
	QList<Effect*> firstList, secondList;
	Parameter *rotateStart, *inverse;

};

#endif //GLZOOMIN_H
