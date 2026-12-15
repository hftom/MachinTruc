#include "engine/util.h"

#include <math.h>

#include <QFileInfo>

#include "vfx/gltitle.h"
#include "vfx/subtitles.h"



GLTitle::GLTitle( QString id, QString name ) : GLFilter( id, name )
{
	TitleSpec s;
	style = addParameter( "style", tr("Style:"), Parameter::PCHOICE, s.style, 0,
		QStringList() << tr("Accent bar") << tr("Boxes") << tr("Underline") << tr("Centered title") << tr("Rolling credits") << tr("Subtitles") << tr("Scrolling ticker") << tr("Counter"), false );
	title = addParameter( "title", tr("Title:"), Parameter::PLINETEXT, s.title, "", "", false );
	subtitle = addParameter( "subtitle", tr("Subtitle:"), Parameter::PLINETEXT, s.subtitle, "", "", false );
	reveal = addParameter( "reveal", tr("Reveal:"), Parameter::PCHOICE, s.reveal, 0,
		QStringList() << tr("Style animation") << tr("Typewriter") << tr("Letter by letter") << tr("Word by word") << tr("Line by line") << tr("Flying letters") << tr("Decoding") << tr("Drawn outline") << tr("Bouncing letters"), false );
	seed = addParameter( "seed", tr("Variation:"), Parameter::PINT, s.seed, 0, 999, false );
	credits = addParameter( "credits", tr("Credits (role : name, # heading, {options}):"), Parameter::PTEXTBLOCK, s.credits, "", "", false );
	credits->help = tr( "One line per row:\n"
		"  role : name        two columns\n"
		"  # heading           in the accent color\n"
		"  any other text    centered\n"
		"\n"
		"Options in braces at the start of a line change that line:\n"
		"  {size=120%, align=left, color=#ff8000}\n"
		"Alone on their line, they hold for the lines which follow, up to {reset}.\n"
		"\n"
		"size=110%   align=left | center | right | justify\n"
		"justify: the lines which follow each other make a paragraph, ended by an empty line,\n"
		"broken into lines of width=60% of the image\n"
		"color=#rrggbb | accent | text   opacity=50%\n"
		"bold, italic (bold=no)   font=Family   space=100% (room above)\n"
		"A line which begins with \\{ shows the brace." );
	srtFile = addParameter( "srtFile", tr("Subtitles file:"), Parameter::PSRTFILE, "", "", "", false );
	srtDelay = addParameter( "srtDelay", tr("Delay:"), Parameter::PDOUBLE, 0.0, -60.0, 60.0, false, " s" );
	font = addParameter( "font", tr("Font:"), Parameter::PFONT, s.family, "", "", false );
	size = addParameter( "size", tr("Size:"), Parameter::PDOUBLE, s.size, 20.0, 300.0, true, "%" );
	textColor = addParameter( "textColor", tr("Text color:"), Parameter::PRGBACOLOR, s.textColor, "", "", false );
	accentColor = addParameter( "accentColor", tr("Accent color:"), Parameter::PRGBACOLOR, s.accentColor, "", "", false );
	xOffset = addParameter( "xOffset", tr("X offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	yOffset = addParameter( "yOffset", tr("Y offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	opacity = addParameter( "opacity", tr("Opacity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	inDuration = addParameter( "inDuration", tr("Appearance:"), Parameter::PDOUBLE, s.inDuration, 0.0, 5.0, false, " s" );
	outDuration = addParameter( "outDuration", tr("Disappearance:"), Parameter::PDOUBLE, s.outDuration, 0.0, 5.0, false, " s" );

	tickerSpeed = addParameter( "tickerSpeed", tr("Scrolling speed:"), Parameter::PDOUBLE, s.tickerSpeed, 10.0, 400.0, false, "%" );
	tickerRepeat = addBooleanParameter( "tickerRepeat", tr("Repeat the text"), s.tickerRepeat );

	counterFrom = addParameter( "counterFrom", tr("Count from:"), Parameter::PINPUTDOUBLE, s.counterFrom, -1000000000.0, 1000000000.0, false );
	counterTo = addParameter( "counterTo", tr("Count to:"), Parameter::PINPUTDOUBLE, s.counterTo, -1000000000.0, 1000000000.0, false );
	counterDecimals = addParameter( "counterDecimals", tr("Decimals:"), Parameter::PINT, s.counterDecimals, 0, 6, false );
	counterDuration = addParameter( "counterDuration", tr("Counting time:"), Parameter::PDOUBLE, s.counterDuration, 0.1, 30.0, false, " s" );
	title->help = tr( "Counter: the # is replaced by the number (\"# €\", \"+# %\"). Without #, the text follows the number." );

	// what each style uses
	foreach ( Parameter *p, QList<Parameter*>() << title << subtitle << reveal << inDuration << outDuration ) {
		p->dependsOn = "style";
		p->shownFor << TitleSpec::BAR << TitleSpec::BOX << TitleSpec::UNDERLINE << TitleSpec::CENTERED;
	}
	// no letters to reveal in the ticker, which goes by at its own speed
	foreach ( Parameter *p, QList<Parameter*>() << title << subtitle << inDuration << outDuration << tickerSpeed << tickerRepeat ) {
		p->dependsOn = "style";
		p->shownFor << TitleSpec::TICKER;
	}
	foreach ( Parameter *p, QList<Parameter*>() << title << subtitle << inDuration << outDuration << counterFrom << counterTo << counterDecimals << counterDuration ) {
		p->dependsOn = "style";
		p->shownFor << TitleSpec::COUNTER;
	}
	// the flying letters only
	seed->dependsOn = "reveal";
	seed->shownFor << TitleSpec::FLYING << TitleSpec::DECODE;
	credits->dependsOn = srtFile->dependsOn = srtDelay->dependsOn = "style";
	credits->shownFor << TitleSpec::CREDITS;
	srtFile->shownFor = srtDelay->shownFor = QList<int>() << TitleSpec::SUBTITLES;
}



void GLTitle::applyPreset( int number )
{
	TitleSpec s = TitleSpec::preset( number );
	style->value = s.style;
	title->value = s.title;
	subtitle->value = s.subtitle;
	reveal->value = s.reveal;
	font->value = s.family;
	accentColor->value = s.accentColor;
	inDuration->value = s.inDuration;
	outDuration->value = s.outDuration;
	counterFrom->value = s.counterFrom;
	counterTo->value = s.counterTo;
	counterDecimals->value = s.counterDecimals;
	counterDuration->value = s.counterDuration;
}



QString GLTitle::titleText()
{
	switch ( style->value.toInt() ) {
		case TitleSpec::CREDITS:
			return tr("Rolling credits");
		case TitleSpec::SUBTITLES: {
			QString file = QFileInfo( srtFile->value.toString() ).fileName();
			return file.isEmpty() ? tr("Subtitles") : file;
		}
		case TitleSpec::COUNTER: {
			// the name of the clip: what the counter ends on
			TitleSpec s;
			s.title = title->value.toString();
			s.counterDecimals = counterDecimals->value.toInt();
			return TitleRenderer::counterText( s, counterTo->value.toDouble() );
		}
		default:
			return title->value.toString();
	}
}



void GLTitle::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" )
		ovdOffset = val;
}



bool GLTitle::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( p );

	// the animation editor converts the moves on the video (pixels) to percents of this size
	ovdReference = QSizeF( src->glWidth, src->glHeight );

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
	s.reveal = getParamValue( reveal ).toInt();
	s.tickerSpeed = getParamValue( tickerSpeed ).toDouble();
	s.tickerRepeat = getParamValue( tickerRepeat ).toBool();
	s.counterFrom = getParamValue( counterFrom ).toDouble();
	s.counterTo = getParamValue( counterTo ).toDouble();
	s.counterDecimals = getParamValue( counterDecimals ).toInt();
	s.counterDuration = getParamValue( counterDuration ).toDouble();
	s.seed = getParamValue( seed ).toInt();
	s.credits = getParamValue( credits ).toString();
	if ( s.style == TitleSpec::SUBTITLES ) {
		// subtitles follow the timeline, so that the clip can be cut or moved
		QSharedPointer<const Subtitles> subtitles = Subtitles::load( getParamValue( srtFile ).toString() );
		if ( subtitles ) {
			int i = subtitles->indexAt( pts / MICROSECOND - getParamValue( srtDelay ).toDouble() );
			if ( i >= 0 )
				s.caption = subtitles->entries[i].text;
		}
	}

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
		.arg( TitleRenderer::state( s, time, length ), 0, 'g', 17 );
	// the times of the appearance and of the leaving, and the length: for some styles the state is only the time, which would
	// not tell that one of them has changed while the picture stays at the same time
	key += QString( "%1|%2|%3|%4|" ).arg( s.counterFrom, 0, 'g', 17 ).arg( s.counterTo, 0, 'g', 17 ).arg( s.counterDecimals ).arg( s.counterDuration, 0, 'g', 17 );
	key += QString::number( s.tickerSpeed ) + (s.tickerRepeat ? "r" : "o") + QString::number( s.reveal ) + "|" + QString::number( s.seed ) + s.caption + (s.style == TitleSpec::CREDITS ? s.credits : QString())
		+ QString( "|%1|%2|%3" ).arg( s.inDuration, 0, 'g', 17 ).arg( s.outDuration, 0, 'g', 17 ).arg( length, 0, 'g', 17 );

	QRect area;
	QRectF layout;
	bool changed = key != e->key;
	if ( s.style == TitleSpec::CREDITS ) {
		// drawn once, then only moved
		QSharedPointer<const CreditsRoll> roll = TitleRenderer::credits( s, src->glWidth, src->glHeight, src->glSAR );
		if ( roll ) {
			double top = TitleRenderer::creditsTop( s, *roll, src->glHeight, time, length );
			e->setRoll( roll, QPointF( roll->left, top ) );
			layout = QRectF( roll->left, 0, roll->width, src->glHeight );
		}
		else
			e->setImage( QImage(), QPoint() );
		e->key.clear();
	}
	else if ( changed || ovdEnabled() ) {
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
