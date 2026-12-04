#ifndef GLCROP_H
#define GLCROP_H

#include "vfx/glfilter.h"



class GLCrop : public GLFilter
{
	Q_OBJECT
public:
	GLCrop( QString id, QString name );
	~GLCrop();

	QString getDescriptor( double pts, Frame *src, Profile *p ); 
	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );

	QList<Effect*> getMovitEffects();
	// moves of the handles on the video, in pixels from the center of the image
	void ovdUpdate( QString type, QVariant val );
	
private:
	void preProcess( double pts, Frame *src, Profile *p );
	// the whole picture is shown, with the frame of what is kept
	bool isEdited( Frame *src ) { return ovdEnabled() && src->editing; }
	void setEdges( const QRectF &kept );

	Parameter *left, *right, *top, *bottom;
	double ptop, pleft, pright, pbottom;
	// the values at the displayed time, in percents
	double shownLeft, shownRight, shownTop, shownBottom;
	// size of a stretch of the frame, waiting for its position
	QSizeF ovdSize;
};

#endif //GLCROP_H
