#ifndef GLTITLE_H
#define GLTITLE_H

#include <movit/effect.h>
#include <movit/effect_util.h>

#include "vfx/glfilter.h"
#include "vfx/titlerenderer.h"



class TitleEffect : public Effect {
public:
	TitleEffect();
	~TitleEffect();

	virtual std::string effect_type_id() const { return "TitleEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("title.frag"); }

	virtual void inform_input_size( unsigned, unsigned width, unsigned height );
	virtual void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num );

	// a premultiplied image drawn pixel for pixel
	void setImage( const QImage &img, const QPoint &pos );
	// where the image is, without sending it again
	void moveImage( const QPointF &pos ) { position = pos; }
	// a tall image scrolling, its top left corner at "pos"
	void setRoll( const QSharedPointer<const CreditsRoll> &r, const QPointF &pos );

	// what the current image was made from
	QString key;

private:
	float opacity;
	float frameWidth, frameHeight;
	GLuint texnum;
	QImage image;
	QPointF position;
	bool reload, smooth;
	// scrolling: the slice of the roll which holds what is on screen
	QSharedPointer<const CreditsRoll> roll;
	QPointF rollPos;
	int sliceIndex, sliceScreen;
	void chooseSlice();
};



// An animated title, appearing at the beginning of its range and leaving at
// the end.
class GLTitle : public GLFilter
{
	Q_OBJECT
public:
	GLTitle( QString id, QString name );

	// set the parameters of a ready made title
	void applyPreset( int number );
	// the text of the title, for the timeline
	QString titleText();

	bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	virtual void ovdUpdate( QString type, QVariant val );

	QList<Effect*> getMovitEffects();

private:
	Parameter *style, *title, *subtitle, *font, *size, *textColor, *accentColor;
	Parameter *xOffset, *yOffset, *opacity, *inDuration, *outDuration;
	Parameter *reveal, *seed, *credits, *srtFile, *srtDelay, *tickerSpeed, *tickerRepeat;
	Parameter *counterFrom, *counterTo, *counterDecimals, *counterDuration;
	QVariant ovdOffset;
};

#endif //GLTITLE_H
