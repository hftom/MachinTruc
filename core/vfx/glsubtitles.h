#ifndef GLSUBTITLES_H
#define GLSUBTITLES_H

#include "vfx/glfilter.h"
#include "vfx/titleeffect.h"



// The subtitles of a file (.srt), shown at their time of the timeline, so that the clip can be cut or moved.
class GLSubtitles : public GLFilter
{
	Q_OBJECT
public:
	GLSubtitles( QString id, QString name );

	// the name of the file, for the timeline
	QString labelText();

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	virtual void ovdUpdate( QString type, QVariant val );

	QList<Effect*> getMovitEffects();
	bool paintPreview( QPainter &painter, double pts, int width, int height, QRect &drawn );

private:
	TitleSpec spec( double pts );

	Parameter *srtFile, *srtDelay, *font, *size, *textColor, *accentColor, *xOffset, *yOffset, *opacity;
	QVariant ovdOffset;
};

#endif //GLSUBTITLES_H
