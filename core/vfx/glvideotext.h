#ifndef GLVIDEOTEXT_H
#define GLVIDEOTEXT_H

#include "gltext.h"



// Uses the glyphs of a text as a window on the input video.
class MyVideoTextEffect : public MyTextEffect {
public:
	MyVideoTextEffect();
	~MyVideoTextEffect();

	virtual std::string effect_type_id() const { return "MyVideoTextEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("video_text.frag"); }

	virtual void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num );
	virtual void setText( const QString &text, int iw, int ih );

private:
	GLuint matteTexnum;
	QImage *matteImage;
};



class GLVideoText : public GLText
{
	Q_OBJECT
public:
	GLVideoText( QString id, QString name );

	QList<Effect*> getMovitEffects();
};

#endif // GLVIDEOTEXT_H
