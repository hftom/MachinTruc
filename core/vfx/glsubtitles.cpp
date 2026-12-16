#include "engine/util.h"

#include <QFileInfo>

#include "vfx/glsubtitles.h"
#include "vfx/subtitles.h"



GLSubtitles::GLSubtitles( QString id, QString name ) : GLFilter( id, name )
{
	TitleSpec s;
	srtFile = addParameter( "srtFile", tr("Subtitles file:"), Parameter::PSRTFILE, "", "", "", false );
	srtDelay = addParameter( "srtDelay", tr("Delay:"), Parameter::PDOUBLE, 0.0, -60.0, 60.0, false, " s" );
	font = addParameter( "font", tr("Font:"), Parameter::PFONT, s.family, "", "", false );
	size = addParameter( "size", tr("Size:"), Parameter::PDOUBLE, s.size, 20.0, 300.0, true, "%" );
	textColor = addParameter( "textColor", tr("Text color:"), Parameter::PRGBACOLOR, s.textColor, "", "", false );
	// the background of the text
	accentColor = addParameter( "accentColor", tr("Background color:"), Parameter::PRGBACOLOR, QColor( 0, 0, 0, 150 ), "", "", false );
	xOffset = addParameter( "xOffset", tr("X offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	yOffset = addParameter( "yOffset", tr("Y offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	opacity = addParameter( "opacity", tr("Opacity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
}



QString GLSubtitles::labelText()
{
	QString file = QFileInfo( srtFile->value.toString() ).fileName();
	return file.isEmpty() ? tr("Subtitles") : file;
}



TitleSpec GLSubtitles::spec( double pts )
{
	TitleSpec s;
	s.family = getParamValue( font ).toString();
	s.size = getParamValue( size, pts ).toDouble();
	s.textColor = getParamValue( textColor ).value<QColor>();
	s.accentColor = getParamValue( accentColor ).value<QColor>();
	s.xOffset = getParamValue( xOffset, pts ).toDouble();
	s.yOffset = getParamValue( yOffset, pts ).toDouble();
	// subtitles follow the timeline, so that the clip can be cut or moved
	QSharedPointer<const Subtitles> subtitles = Subtitles::load( getParamValue( srtFile ).toString() );
	if ( subtitles ) {
		int i = subtitles->indexAt( pts / MICROSECOND - getParamValue( srtDelay ).toDouble() );
		if ( i >= 0 )
			s.caption = subtitles->entries[i].text;
	}
	return s;
}



void GLSubtitles::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" )
		ovdOffset = val;
}



bool GLSubtitles::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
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
	TitleEffect *e = (TitleEffect*)el[0];
	// only the caption changes the picture
	QString key = QString( "%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|" ).arg( s.family ).arg( s.size ).arg( s.textColor.rgba() ).arg( s.accentColor.rgba() )
		.arg( s.xOffset ).arg( s.yOffset ).arg( src->glWidth ).arg( src->glHeight ).arg( src->glSAR ).arg( 0 ) + s.caption;

	QRect area;
	QRectF layout;
	bool changed = key != e->key;
	if ( changed || ovdEnabled() ) {
		QImage image = TitleRenderer::renderSubtitle( s, src->glWidth, src->glHeight, src->glSAR, area, layout );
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



// a caption to see what they look like, the file has none at that moment
bool GLSubtitles::paintPreview( QPainter &painter, double pts, int width, int height, QRect &drawn )
{
	TitleSpec s = spec( pts );
	if ( s.caption.isEmpty() )
		s.caption = tr("Subtitle of the video");
	QRect area;
	QRectF layout;
	QImage image = TitleRenderer::renderSubtitle( s, width, height, 1.0, area, layout );
	if ( image.isNull() )
		return false;
	painter.setOpacity( getParamValue( opacity, pts ).toDouble() );
	painter.drawImage( area.topLeft(), image );
	painter.setOpacity( 1.0 );
	drawn = area;
	return true;
}



QList<Effect*> GLSubtitles::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new TitleEffect() );
	return list;
}
