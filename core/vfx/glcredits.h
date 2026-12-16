#ifndef GLCREDITS_H
#define GLCREDITS_H

#include "vfx/glfilter.h"
#include "vfx/titleeffect.h"



// The rolling credits: a list of rows which goes up the picture over the length of the clip, however long it is.
class GLCredits : public GLFilter
{
	Q_OBJECT
public:
	GLCredits( QString id, QString name );

	// what the timeline shows for the clip
	QString labelText() { return tr("Rolling credits"); }

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	virtual void ovdUpdate( QString type, QVariant val );

	QList<Effect*> getMovitEffects();
	bool paintPreview( QPainter &painter, double pts, int width, int height, QRect &drawn );

private:
	TitleSpec spec( double pts );

	Parameter *credits, *font, *size, *textColor, *accentColor, *xOffset, *yOffset, *opacity;
	QVariant ovdOffset;
};

#endif //GLCREDITS_H
