#include "glvideotext.h"



// large bold font by default, so that the video is visible inside the glyphs
GLVideoText::GLVideoText( QString id, QString name ) : GLText( id, name,
	"Arial,250,-1,5,75,0,0,0,0,0|250|1|0|#ffffff.255|#000000.0|2|0|#ffffff.255|0|50|50\nText" )
{
}



QList<Effect*> GLVideoText::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MyVideoTextEffect() );
	return list;
}



MyVideoTextEffect::MyVideoTextEffect() : matteImage( NULL )
{
	glGenTextures( 1, &matteTexnum );
}



MyVideoTextEffect::~MyVideoTextEffect()
{
	glDeleteTextures( 1, &matteTexnum );
	delete matteImage;
}



void MyVideoTextEffect::setText( const QString &text, int iw, int ih )
{
	if ( text == currentText )
		return;

	currentText = text;
	iwidth = iw;
	iheight = ih;

	delete currentImage;
	currentImage = drawImage( DECORATION );
	delete matteImage;
	matteImage = drawImage( MATTE );

	imgWidth = currentImage->width();
	imgHeight = currentImage->height();
	reload = true;
}



void MyVideoTextEffect::set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num )
{
	// uploads and binds the decoration texture, sets offset and scale
	MyTextEffect::set_gl_state( glsl_program_num, prefix, sampler_num );

	glActiveTexture( GL_TEXTURE0 + *sampler_num );
	glBindTexture( GL_TEXTURE_2D, matteTexnum );
	if ( matteImage ) {
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, matteImage->width(), matteImage->height(), 0, GL_BGRA, GL_UNSIGNED_BYTE, matteImage->constBits() );

		delete matteImage;
		matteImage = NULL;
	}
	set_uniform_int( glsl_program_num, prefix, "matte_tex", *sampler_num );
	++*sampler_num;
}
