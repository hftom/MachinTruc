#include "engine/util.h"

#include "vfx/glcredits.h"



GLCredits::GLCredits( QString id, QString name ) : GLFilter( id, name )
{
	TitleSpec s;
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
	font = addParameter( "font", tr("Font:"), Parameter::PFONT, s.family, "", "", false );
	size = addParameter( "size", tr("Size:"), Parameter::PDOUBLE, s.size, 20.0, 300.0, true, "%" );
	textColor = addParameter( "textColor", tr("Text color:"), Parameter::PRGBACOLOR, s.textColor, "", "", false );
	accentColor = addParameter( "accentColor", tr("Accent color:"), Parameter::PRGBACOLOR, s.accentColor, "", "", false );
	xOffset = addParameter( "xOffset", tr("X offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	yOffset = addParameter( "yOffset", tr("Y offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	opacity = addParameter( "opacity", tr("Opacity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
}



TitleSpec GLCredits::spec( double pts )
{
	TitleSpec s;
	s.family = getParamValue( font ).toString();
	s.size = getParamValue( size, pts ).toDouble();
	s.textColor = getParamValue( textColor ).value<QColor>();
	s.accentColor = getParamValue( accentColor ).value<QColor>();
	s.xOffset = getParamValue( xOffset, pts ).toDouble();
	s.yOffset = getParamValue( yOffset, pts ).toDouble();
	s.credits = getParamValue( credits ).toString();
	return s;
}



void GLCredits::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" )
		ovdOffset = val;
}



bool GLCredits::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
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

	TitleSpec s = spec( pts );
	// without a range (as a source filter), stay in the middle
	double length = getLength() / MICROSECOND;
	double time = (pts - getPosition() - getPositionOffset()) / MICROSECOND;
	if ( length <= 0 ) {
		length = 3600;
		time = 1800;
	}

	// drawn once, then only moved
	TitleEffect *e = (TitleEffect*)el[0];
	QRectF layout;
	QSharedPointer<const CreditsRoll> roll = TitleRenderer::credits( s, src->glWidth, src->glHeight, src->glSAR );
	if ( roll ) {
		double top = TitleRenderer::creditsTop( s, *roll, src->glHeight, time, length );
		e->setRoll( roll, QPointF( roll->left, top ) );
		layout = QRectF( roll->left, 0, roll->width, src->glHeight );
	}
	else
		e->setImage( QImage(), QPoint() );
	e->key.clear();

	if ( ovdEnabled() ) {
		double xof = src->glWidth * s.xOffset / 100.0;
		double yof = src->glHeight * s.yOffset / 100.0;
		src->glOVD = FilterTransform::TRANSLATE;
		src->glOVDRect = layout.translated( -src->glWidth / 2.0 - xof, -src->glHeight / 2.0 - yof );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, xof, yof ) );
	}

	return e->set_float( "opacity", getParamValue( opacity, pts ).toFloat() );
}



bool GLCredits::paintPreview( QPainter &painter, double pts, int width, int height, QRect &drawn )
{
	double length = getLength() / MICROSECOND;
	double time = (pts - getPosition() - getPositionOffset()) / MICROSECOND;
	QRect area;
	QRectF layout;
	QImage image = TitleRenderer::renderCredits( spec( pts ), width, height, 1.0, time, length > 0 ? length : 20, area, layout );
	if ( image.isNull() )
		return false;
	painter.setOpacity( getParamValue( opacity, pts ).toDouble() );
	painter.drawImage( area.topLeft(), image );
	painter.setOpacity( 1.0 );
	drawn = area;
	return true;
}



QList<Effect*> GLCredits::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new TitleEffect() );
	return list;
}
