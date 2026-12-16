#include "engine/util.h"

#include <math.h>

#include "vfx/titleeffect.h"



TitleEffect::TitleEffect() : opacity( 1 ), frameWidth( 1 ), frameHeight( 1 ), reload( true ), smooth( false ), sliceIndex( 0 ), sliceScreen( 0 )
{
	register_float( "opacity", &opacity );
	glGenTextures( 1, &texnum );
}



TitleEffect::~TitleEffect()
{
	glDeleteTextures( 1, &texnum );
}



void TitleEffect::inform_input_size( unsigned, unsigned width, unsigned height )
{
	frameWidth = width;
	frameHeight = height;
}



void TitleEffect::setImage( const QImage &img, const QPoint &pos )
{
	roll.clear();
	image = img;
	position = pos;
	reload = true;
	smooth = false;
}



void TitleEffect::setRoll( const QSharedPointer<const CreditsRoll> &r, const QPointF &pos )
{
	// the slice is chosen when drawing, as the size of the frame is known by then
	if ( roll != r )
		sliceScreen = 0;
	roll = r;
	rollPos = pos;
	smooth = true;
}



// The roll is drawn in slices of two screens, one every screen: what is on screen is always in one of them, which
// is drawn when the roll reaches it and sent to the card once, and not for each picture.
void TitleEffect::chooseSlice()
{
	int screen = qMax( 1, (int)ceil( frameHeight ) );
	int index = (int)floor( floor( -rollPos.y() ) / screen );
	int first = index * screen;
	if ( index != sliceIndex || screen != sliceScreen || image.isNull() ) {
		sliceIndex = index;
		sliceScreen = screen;
		// two more rows: the shader interpolates between two pixels
		image = roll->draw( first, 2 * screen + 4 );
		reload = true;
	}
	// between two pixels, the shader interpolates: the motion stays regular
	position = QPointF( rollPos.x(), rollPos.y() + first );
}



void TitleEffect::set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num )
{
	Effect::set_gl_state( glsl_program_num, prefix, sampler_num );

	if ( !roll.isNull() )
		chooseSlice();

	// nothing to show is a transparent pixel
	if ( image.isNull() && reload ) {
		image = QImage( 1, 1, QImage::Format_ARGB32_Premultiplied );
		image.fill( 0 );
		position = QPointF( -10, -10 );
	}

	glActiveTexture( GL_TEXTURE0 + *sampler_num );
	glBindTexture( GL_TEXTURE_2D, texnum );
	if ( reload ) {
		GLint filter = GL_LINEAR;
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, image.width(), image.height(), 0, GL_BGRA, GL_UNSIGNED_BYTE, image.constBits() );
		reload = false;
	}
	set_uniform_int( glsl_program_num, prefix, "image", *sampler_num );
	++*sampler_num;

	float pos[2] = { (float)position.x(), (float)position.y() };
	float isize[2] = { (float)qMax( 1, image.width() ), (float)qMax( 1, image.height() ) };
	float fsize[2] = { frameWidth, frameHeight };
	set_uniform_vec2( glsl_program_num, prefix, "position", pos );
	set_uniform_vec2( glsl_program_num, prefix, "image_size", isize );
	set_uniform_vec2( glsl_program_num, prefix, "frame_size", fsize );
}
