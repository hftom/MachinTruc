#ifndef GLTEXT_H
#define GLTEXT_H

#include <QImage>

#include <movit/effect_util.h>
#include <movit/effect_chain.h>
#include <movit/util.h>

#include "glfilter.h"



class MyTextEffect : public Effect {
public:
	MyTextEffect() : iwidth(1), iheight(1), imgWidth(1), imgHeight(1),
		top(0), left(0), opacity(1), zoom(1), reload(true), currentImage( NULL )
	{
		register_float( "top", &top );
		register_float( "left", &left );
		register_float( "opacity", &opacity );
		register_float( "zoom", &zoom );
		glGenTextures( 1, &texnum );
		//setText( ".", 1, 1 );
	}
	
	virtual ~MyTextEffect() {
		glDeleteTextures( 1, &texnum );
		if (currentImage) {
			delete currentImage;
		}
	}
	
	virtual std::string effect_type_id() const { return "MyTextEffect"; }
	std::string output_fragment_shader() { return GLFilter::getShader("text.frag"); }
	
	virtual void inform_input_size(unsigned, unsigned width, unsigned height) {
		iwidth = width;
		iheight = height;
	}
	
	virtual void set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num ) {
		Effect::set_gl_state( glsl_program_num, prefix, sampler_num );

		if ( reload ) {
			// no text was given (an empty one is the first): a transparent point, and not the picture which is not there
			if ( !currentImage ) {
				currentImage = new QImage( 1, 1, QImage::Format_ARGB32_Premultiplied );
				currentImage->fill( Qt::transparent );
				imgWidth = imgHeight = 1;
			}
			glActiveTexture( GL_TEXTURE0 + *sampler_num );
			glBindTexture( GL_TEXTURE_2D, texnum );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER );
			glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, imgWidth, imgHeight, 0, GL_BGRA, GL_UNSIGNED_BYTE, currentImage->constBits() );
			
			delete currentImage;
			currentImage = NULL;
			reload = false;
		}
		
		float oleft = ((iwidth - imgWidth) / 2.0f) + left;
		float otop = ((iheight - imgHeight) / 2.0f) + top;

		float offset[2] = { oleft / iwidth, ( iheight - imgHeight - otop ) / iheight };
		float scale[2] = { iwidth / imgWidth, iheight / imgHeight };
		if ( zoom != 1.0f ) {
			// the image grows or shrinks around its center
			float z = qMax( zoom, 0.001f );
			for ( int i = 0; i < 2; ++i ) {
				offset[i] = offset[i] + 0.5f / scale[i] - 0.5f * z / scale[i];
				scale[i] /= z;
			}
		}
		set_uniform_vec2( glsl_program_num, prefix, "offset", offset );
		set_uniform_vec2( glsl_program_num, prefix, "scale", scale );
		
		glActiveTexture( GL_TEXTURE0 + *sampler_num );
		glBindTexture( GL_TEXTURE_2D, texnum );
		set_uniform_int( glsl_program_num, prefix, "string_tex", *sampler_num );
		++*sampler_num;
	}
	
	// FULL: the whole title. DECORATION: background and outline only.
	// MATTE: glyphs fill only, opaque. All layers share the same geometry.
	enum Layer { FULL, DECORATION, MATTE };

	QImage* drawImage( Layer layer = FULL );

	virtual void setText( const QString &text, int iw, int ih ) {
		if ( text != currentText ) {
			currentText = text;
			iwidth = iw;
			iheight = ih;
			if ( currentImage )
				delete currentImage;
			currentImage = drawImage();
			imgWidth = currentImage->width();
			imgHeight = currentImage->height();
			reload = true;
		}
	}
	
	float getImageWidth() { return imgWidth; }
	float getImageHeight() { return imgHeight; }

protected:
	float iwidth, iheight;
	float imgWidth, imgHeight;
	float top, left;
	float opacity;
	float zoom;
	
	GLuint texnum;
	QString currentText;
	bool reload;
	QImage *currentImage;
};



class GLText : public GLFilter
{
	Q_OBJECT
public:
	GLText( QString id, QString name );
	
	virtual bool process( const QList<Effect*> &el, double pts, Frame *src, Profile *p );
	virtual void ovdUpdate( QString type, QVariant val );
	
	QList<Effect*> getMovitEffects();
	
protected:
	GLText( QString id, QString name, QString defaultText );
	
private:
	void addParameters( const QString &defaultText );
	
	Parameter *editor;
	Parameter *opacity;
	Parameter *xOffset, *yOffset;
	Parameter *animation, *inDuration, *outDuration;
	QVariant ovdOffset;
};

#endif // GLTEXT_H
