#include "engine/util.h"

#include "vfx/gltitle.h"



GLTitle::GLTitle( QString id, QString name ) : GLFilter( id, name )
{
	TitleSpec s;
	style = addParameter( "style", tr("Style:"), Parameter::PCHOICE, s.style, 0,
		QStringList() << tr("Accent bar") << tr("Boxes") << tr("Underline") << tr("Centered title"), false );
	title = addParameter( "title", tr("Title:"), Parameter::PLINETEXT, s.title, "", "", false );
	subtitle = addParameter( "subtitle", tr("Subtitle:"), Parameter::PLINETEXT, s.subtitle, "", "", false );
	font = addParameter( "font", tr("Font:"), Parameter::PFONT, s.family, "", "", false );
	size = addParameter( "size", tr("Size:"), Parameter::PDOUBLE, s.size, 20.0, 300.0, true, "%" );
	textColor = addParameter( "textColor", tr("Text color:"), Parameter::PRGBACOLOR, s.textColor, "", "", false );
	accentColor = addParameter( "accentColor", tr("Accent color:"), Parameter::PRGBACOLOR, s.accentColor, "", "", false );
	xOffset = addParameter( "xOffset", tr("X offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	yOffset = addParameter( "yOffset", tr("Y offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	opacity = addParameter( "opacity", tr("Opacity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	inDuration = addParameter( "inDuration", tr("Appearance:"), Parameter::PDOUBLE, s.inDuration, 0.0, 5.0, false, " s" );
	outDuration = addParameter( "outDuration", tr("Disappearance:"), Parameter::PDOUBLE, s.outDuration, 0.0, 5.0, false, " s" );
}



void GLTitle::applyPreset( int number )
{
	TitleSpec s = TitleSpec::preset( number );
	style->value = s.style;
	title->value = s.title;
	subtitle->value = s.subtitle;
	accentColor->value = s.accentColor;
	inDuration->value = s.inDuration;
	outDuration->value = s.outDuration;
}



QString GLTitle::titleText()
{
	return title->value.toString();
}



void GLTitle::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" )
		ovdOffset = val;
}



bool GLTitle::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( p );

	if ( !ovdOffset.isNull() ) {
		QPointF pos = ovdOffset.toPointF();
		if ( !xOffset->graph.keys.count() )
			xOffset->value = pos.x() * 100.0 / src->glWidth;
		if ( !yOffset->graph.keys.count() )
			yOffset->value = pos.y() * 100.0 / src->glHeight;
		ovdOffset = QVariant();
	}

	TitleSpec s;
	s.style = getParamValue( style ).toInt();
	s.title = getParamValue( title ).toString();
	s.subtitle = getParamValue( subtitle ).toString();
	s.family = getParamValue( font ).toString();
	s.size = getParamValue( size, pts ).toDouble();
	s.textColor = getParamValue( textColor ).value<QColor>();
	s.accentColor = getParamValue( accentColor ).value<QColor>();
	s.xOffset = getParamValue( xOffset, pts ).toDouble();
	s.yOffset = getParamValue( yOffset, pts ).toDouble();
	s.inDuration = getParamValue( inDuration ).toDouble();
	s.outDuration = getParamValue( outDuration ).toDouble();

	// without a range (as a source filter), stay fully shown
	double length = getLength() / MICROSECOND;
	double time = (pts - getPosition() - getPositionOffset()) / MICROSECOND;
	if ( length <= 0 ) {
		length = 3600;
		time = 1800;
	}

	TitleEffect *e = (TitleEffect*)el[0];
	QString key = QString( "%1|%2|%3|%4|%5|%6|%7|%8|%9" ).arg( s.style ).arg( s.title ).arg( s.subtitle ).arg( s.family )
		.arg( s.size ).arg( s.textColor.rgba() ).arg( s.accentColor.rgba() ).arg( s.xOffset ).arg( s.yOffset )
		+ QString( "|%1|%2|%3|%4" ).arg( src->glWidth ).arg( src->glHeight ).arg( src->glSAR )
		.arg( TitleRenderer::state( s, time, length ), 0, 'f', 5 );

	QRect area;
	QRectF layout;
	bool changed = key != e->key;
	if ( changed || ovdEnabled() ) {
		QImage image = TitleRenderer::render( s, src->glWidth, src->glHeight, src->glSAR, time, length, area, layout );
		if ( changed ) {
			e->setImage( image, area.topLeft() );
			e->key = key;
		}
	}

	if ( ovdEnabled() ) {
		double xof = src->glWidth * s.xOffset / 100.0;
		double yof = src->glHeight * s.yOffset / 100.0;
		src->glOVD = FilterTransform::TRANSLATE;
		src->glOVDRect = layout.translated( -src->glWidth / 2.0 - xof, -src->glHeight / 2.0 - yof );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, xof, yof ) );
	}

	return e->set_float( "opacity", getParamValue( opacity, pts ).toFloat() );
}



QList<Effect*> GLTitle::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new TitleEffect() );
	return list;
}



TitleEffect::TitleEffect() : opacity( 1 ), frameWidth( 1 ), frameHeight( 1 ), reload( true )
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
	image = img;
	position = pos;
	reload = true;
}



void TitleEffect::set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num )
{
	Effect::set_gl_state( glsl_program_num, prefix, sampler_num );

	// nothing to show is a transparent pixel
	if ( image.isNull() && reload ) {
		image = QImage( 1, 1, QImage::Format_ARGB32 );
		image.fill( 0 );
		position = QPoint( -10, -10 );
	}

	glActiveTexture( GL_TEXTURE0 + *sampler_num );
	glBindTexture( GL_TEXTURE_2D, texnum );
	if ( reload ) {
		// drawn pixel for pixel
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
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
