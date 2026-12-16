#include <math.h>

#include <QFontMetricsF>
#include <QLocale>
#include <QPainter>

#include "engine/util.h"
#include "vfx/glshape.h"
#include "vfx/titleeffect.h"
#include "vfx/textdraw.h"

#include "vfx/overlaytext.h"

using namespace TextDraw;



TextSpec::TextSpec() :
	family( "Sans Serif" ),
	bold( true ),
	italic( false ),
	color( 255, 255, 255 ),
	accent( 255, 176, 0 ),
	size( 6 ),
	align( CENTER ),
	edge( CENTER ),
	spacing( 0 ),
	drift( 0 ),
	shadow( 0 ),
	outline( 0 ),
	outlineColor( 0, 0, 0 ),
	reveal( WHOLE ),
	seed( 0 ),
	content( PLAIN ),
	countFrom( 0 ),
	countTo( 1000 ),
	value( 0 ),
	decimals( 0 ),
	scroll( false ),
	scrolled( -1 ),
	repeat( true ),
	separator( QString( QChar( 0x2022 ) ) ),
	window( 100 ),
	boxShape( ShapeSpec::ROUNDED ),
	radius( 25 ),
	tipX( 20 ),
	tipY( 90 ),
	tipWidth( 30 ),
	boxColor( 0, 0, 0, 0 ),
	borderColor( 255, 255, 255 ),
	border( 0 ),
	boxShadow( 0 ),
	padding( 40 ),
	minWidth( 0 ),
	minHeight( 0 ),
	rotation( 0 ),
	zoom( 1 )
{
}



namespace {

// the number between what comes before and after it, with digits which are all the same width so that it does not shake
Line counterLine( const TextSpec &s, const QString &before, const QString &after, double px, double spacing )
{
	QFont font = makeFont( s.family, px, s.bold, spacing, s.italic );
	QFontMetricsF metrics( font );
	double cell = 0;
	for ( int d = 0; d <= 9; ++d )
		cell = qMax( cell, metrics.horizontalAdvance( QChar( '0' + d ) ) );
	auto advance = [&]( QChar c ) { return c.isDigit() ? cell : metrics.horizontalAdvance( c ); };
	auto widthOf = [&]( const QString &t ) {
		double total = 0;
		for ( int i = 0; i < t.size(); ++i )
			total += advance( t[i] );
		return total;
	};
	int decimals = qBound( 0, s.decimals, 6 );
	QString number = QLocale().toString( s.value, 'f', decimals );
	// room for the longest of the numbers
	double room = qMax( widthOf( number ), qMax( widthOf( QLocale().toString( s.countFrom, 'f', decimals ) ),
		widthOf( QLocale().toString( s.countTo, 'f', decimals ) ) ) );
	double beforeWidth = widthOf( before ), x = 0;

	Line line;
	line.font = font;
	// what comes before goes with the number, what comes after stays where it is
	QString shown = before + number + after;
	double right = beforeWidth + room;
	x = right - widthOf( number ) - beforeWidth;
	for ( int i = 0; i < shown.size(); ++i ) {
		double w1 = metrics.horizontalAdvance( shown[i] );
		if ( i == before.size() + number.size() )
			x = right;
		line.path.addText( x + ( advance( shown[i] ) - w1 ) / 2, 0, font, QString( shown[i] ) );
		x += advance( shown[i] );
	}
	line.width = beforeWidth + room + widthOf( after );
	line.ascent = metrics.ascent();
	line.descent = metrics.descent();
	return line;
}

// how long the letters take to appear, in steps of the one which comes next
double revealFade( int reveal )
{
	switch ( reveal ) {
		case TYPEWRITER: return 1;
		case LETTERS: return 4;
		case FLYING: return 6;
		case DECODE: return 5;
		case OUTLINE: return 6;
		case BOUNCE: return 5;
		default: return 1.5;
	}
}

}



double TextRenderer::counterValue( const TextSpec &s, double time, double duration )
{
	// slowing down as it gets there
	double p = qBound( 0.0, time / qMax( duration, 0.01 ), 1.0 );
	double e = 1.0 - pow( 1.0 - p, 3 );
	return s.countFrom + ( s.countTo - s.countFrom ) * e;
}



QImage TextRenderer::render( const TextSpec &s, int width, int height, double sar, double reveal, double progress,
	const QPointF &anchor, QRect &area, QRectF &layout, QSizeF *boxSize )
{
	area = QRect();
	layout = QRectF();
	if ( width < 1 || height < 1 )
		return QImage();
	if ( sar <= 0 )
		sar = 1;

	// laid out in square pixels, squeezed horizontally when drawn
	double w = width * sar, h = height;
	double z = qBound( 0.01, s.zoom, 20.0 );
	double u = h / 1080.0 * z;
	double px = qMax( 4.0, h * s.size / 100.0 * z );
	double spacing = ( s.spacing + s.drift * qBound( 0.0, progress, 1.0 ) ) * px / 100.0;
	bool scrolling = s.scroll && s.content == TextSpec::PLAIN && s.scrolled >= 0;
	int revealKind = s.content == TextSpec::COUNTER || scrolling ? (int)WHOLE : s.reveal;
	bool revealed = revealKind != WHOLE;

	// the lines
	QVector<Line> lines;
	QString text = s.text;
	if ( scrolling )
		text = text.simplified();
	QStringList rows = text.split( '\n' );
	if ( s.content == TextSpec::COUNTER ) {
		int at = -1;
		for ( int i = 0; i < rows.count() && at < 0; ++i )
			if ( rows[i].contains( '#' ) )
				at = i;
		if ( at < 0 ) {
			// without a "#", the text follows the number
			rows[0] = rows[0].trimmed().isEmpty() ? QString( "#" ) : "# " + rows[0];
			at = 0;
		}
		int pos = rows[at].indexOf( '#' );
		for ( int i = 0; i < rows.count(); ++i ) {
			if ( i == at )
				lines << counterLine( s, rows[i].left( pos ), rows[i].mid( pos + 1 ), px, spacing );
			else
				lines << makeLine( rows[i], s.family, px, s.bold, spacing, WHOLE, s.italic );
		}
	}
	else {
		foreach ( const QString &row, rows )
			lines << makeLine( row, s.family, px, s.bold, spacing, scrolling ? (int)WHOLE : revealKind, s.italic );
	}

	double gap = 0.12 * px;
	double blockW = 0, blockH = 0;
	for ( int i = 0; i < lines.count(); ++i ) {
		blockW = qMax( blockW, lines[i].width );
		// an empty line keeps the height of the text
		double lh = lines[i].ascent + lines[i].descent;
		if ( lh <= 0 ) {
			QFontMetricsF metrics( makeFont( s.family, px, s.bold, 0, s.italic ) );
			lh = metrics.ascent() + metrics.descent();
			lines[i].ascent = metrics.ascent();
			lines[i].descent = metrics.descent();
		}
		blockH += lh + ( i ? gap : 0 );
	}
	if ( s.text.trimmed().isEmpty() && s.content == TextSpec::PLAIN )
		blockW = 0;

	// the box
	ShapeSpec box;
	box.shape = s.boxShape;
	box.radius = s.radius;
	box.tipX = s.tipX;
	box.tipY = s.tipY;
	box.tipWidth = s.tipWidth;
	box.rotation = s.rotation;
	box.fill = ShapeSpec::SOLID;
	box.fillColor = s.boxColor;
	box.border = s.border;
	box.borderColor = s.borderColor;
	box.shadow = s.boxShadow;
	bool hasBox = s.boxColor.alpha() > 0 || ( s.border > 0 && s.borderColor.alpha() > 0 );
	double pad = s.padding / 100.0 * px;
	// the corners of a shape which is not a rectangle leave less room for the text
	double room = s.boxShape == ShapeSpec::RECTANGLE || s.boxShape == ShapeSpec::ROUNDED || s.boxShape == ShapeSpec::BUBBLE ? 1.0 : ShapeRenderer::textRoom( s.boxShape );
	double boxW = blockW / room + 2 * pad, boxH = blockH / room + 2 * pad;
	if ( scrolling )
		boxW = qMax( 1.0, w * s.window / 100.0 * z );
	boxW = qMax( boxW, w * s.minWidth / 100.0 * z );
	boxH = qMax( boxH, h * s.minHeight / 100.0 * z );
	boxW = qMax( 1.0, boxW );
	boxH = qMax( 1.0, boxH );
	if ( hasBox ) {
		box.width = boxW / w * 100.0;
		box.height = boxH / h * 100.0;
	}

	if ( boxSize )
		*boxSize = QSizeF( boxW, boxH );
	QTransform turn = ShapeRenderer::transform( box, sar );
	layout = turn.mapRect( QRectF( -boxW / 2, -boxH / 2, boxW, boxH ) );

	// where it goes: the room of the text, with some more for the italic overhangs and the outline
	double margin = 24 * u + 2 + s.outline * u * 2;
	QRect picture( -3 * width, -3 * height, 7 * width, 7 * height );
	QRectF textRoom = scrolling ? QRectF( -boxW / 2, -blockH / 2, boxW, blockH ) : QRectF( -blockW / 2, -blockH / 2, blockW, blockH );
	area = turn.mapRect( textRoom.adjusted( -margin, -margin, margin, margin ) ).toAlignedRect();
	QRect boxArea;
	if ( hasBox ) {
		boxArea = ShapeRenderer::bounds( box, width, height, sar ).intersected( picture );
		area = area.united( boxArea );
	}
	// the letters come from the edges of the picture: while they fly, it is all drawn
	if ( ( revealKind == FLYING || revealKind == BOUNCE ) && reveal < 1.0 )
		area = QRect( qRound( -anchor.x() ), qRound( -anchor.y() ), width, height );
	area = area.intersected( picture );
	if ( area.isEmpty() || ( blockW <= 0 && !hasBox ) )
		return QImage();

	QImage image( area.size(), QImage::Format_ARGB32_Premultiplied );
	image.fill( Qt::transparent );
	QPainter p( &image );
	p.setRenderHints( QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform );
	if ( hasBox ) {
		QImage back = ShapeRenderer::render( box, width, height, sar );
		if ( !back.isNull() )
			p.drawImage( boxArea.topLeft() - area.topLeft(), back );
	}
	p.setTransform( turn * QTransform::fromTranslate( -area.x(), -area.y() ) );

	double shadow = s.shadow * u, outlineWidth = s.outline * u;
	Outline stroke( outlineWidth, s.outlineColor );
	const Outline *outline = outlineWidth > 0 ? &stroke : NULL;
	QRectF everything( -1e6, -1e6, 2e6, 2e6 );

	if ( scrolling ) {
		if ( !lines.isEmpty() ) {
			const Line &item = lines[0];
			p.save();
			p.setClipPath( ShapeRenderer::path( box, boxW, boxH ), Qt::IntersectClip );
			Line mark = makeLine( s.separator, s.family, px, s.bold, spacing, WHOLE, s.italic );
			double between = px, period = item.width + 2 * between + mark.width;
			double baseline = ( item.ascent - item.descent ) / 2;
			int first = qMax( 0, (int)floor( ( s.scrolled - boxW - item.width ) / period ) );
			int last = (int)ceil( s.scrolled / period ) - 1;
			// once: only the first time, then nothing more comes
			if ( !s.repeat )
				last = qMin( last, 0 );
			for ( int k = first; k <= last; ++k ) {
				double x = boxW / 2 + k * period - s.scrolled;
				drawLine( p, item, x, baseline, s.color, everything, 1.0, shadow, outline );
				if ( s.repeat && mark.width > 0 )
					drawLine( p, mark, x + item.width + between, baseline, s.accent, everything, 1.0, shadow, outline );
			}
			p.restore();
		}
	}
	else if ( reveal > 0 ) {
		// the letters of all the lines appear in turn, the first line first
		int count = 0;
		for ( int i = 0; i < lines.count(); ++i )
			count += lines[i].units.count();
		double fade = revealFade( revealKind );
		double position = revealKind == TYPEWRITER ? reveal * count : reveal * ( count - 1 + fade );
		// where the flying letters come from depends on the text and on the variation: the same at each picture
		int seed = int( qHash( s.text + QChar( '\n' ) + QString::number( s.seed ) ) & 0xfffff ) * 64;
		QPointF origin( anchor.x() * sar, anchor.y() );
		double y = -blockH / 2;
		int first = 0;
		for ( int i = 0; i < lines.count(); ++i ) {
			const Line &line = lines[i];
			double x = s.align == TextSpec::LEFT ? -blockW / 2 : ( s.align == TextSpec::RIGHT ? blockW / 2 - line.width : -line.width / 2 );
			double baseline = y + line.ascent;
			if ( !revealed || line.units.isEmpty() )
				drawLine( p, line, x, baseline, s.color, everything, revealed ? qMin( 1.0, reveal ) : 1.0, shadow, outline );
			else if ( revealKind == TYPEWRITER )
				drawUnits( p, line, x, baseline, s.color, shadow, revealKind, position, first, QSizeF(), 0, QColor(), QPointF(), outline );
			else {
				for ( int j = 0; j < line.units.count(); ++j ) {
					// how far this one is
					double done = ( position - first - j ) / fade;
					if ( done <= 0 )
						continue;
					Line single = line;
					single.units = QVector<Unit>() << line.units[j];
					drawUnits( p, single, x, baseline, s.color, shadow, revealKind, done, 0, QSizeF( w, h ), seed + first + j, s.accent, origin, outline );
				}
			}
			first += line.units.count();
			y += line.ascent + line.descent + gap;
		}
	}
	p.end();
	return image;
}



GLOverlayText::GLOverlayText( QString id, QString name ) : GLFilter( id, name )
{
	TextSpec s;
	text = addParameter( "text", tr("Text:"), Parameter::PTEXTBLOCK, tr("Text"), "", "", false );
	font = addParameter( "font", tr("Font:"), Parameter::PFONT, s.family, "", "", false );
	bold = addBooleanParameter( "bold", tr("Bold"), s.bold );
	italic = addBooleanParameter( "italic", tr("Italic"), s.italic );
	size = addParameter( "size", tr("Size:"), Parameter::PDOUBLE, s.size, 0.5, 60.0, true, "%" );
	size->help = tr( "Of the height of the picture." );
	textColor = addParameter( "textColor", tr("Text color:"), Parameter::PRGBACOLOR, s.color, "", "", false );
	accentColor = addParameter( "accentColor", tr("Accent color:"), Parameter::PRGBACOLOR, s.accent, "", "", false );
	accentColor->help = tr( "The color of the letters which are not yet the right ones, of the drawn outline and of the separator of a scrolling text." );
	align = addParameter( "align", tr("Alignment:"), Parameter::PCHOICE, s.align, 0,
		QStringList() << tr("Left") << tr("Center") << tr("Right"), false );
	edge = addParameter( "edge", tr("Position of:"), Parameter::PCHOICE, s.edge, 0,
		QStringList() << tr("Left edge") << tr("Center") << tr("Right edge"), false );
	edge->help = tr( "What the X and Y offsets place: the text grows to the right from its left edge, to the left from its right edge." );
	spacing = addParameter( "spacing", tr("Letter spacing:"), Parameter::PDOUBLE, s.spacing, -20.0, 100.0, false, "%" );
	drift = addParameter( "drift", tr("Spacing added by the end:"), Parameter::PDOUBLE, s.drift, 0.0, 100.0, false, "%" );
	drift->help = tr( "The letters slowly drift apart during the clip." );
	shadow = addParameter( "shadow", tr("Shadow:"), Parameter::PDOUBLE, s.shadow, 0.0, 30.0, false );
	outline = addParameter( "outline", tr("Outline:"), Parameter::PDOUBLE, s.outline, 0.0, 30.0, false );
	outlineColor = addParameter( "outlineColor", tr("Outline color:"), Parameter::PRGBACOLOR, s.outlineColor, "", "", false );

	xOffset = addParameter( "xOffset", tr("X offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	yOffset = addParameter( "yOffset", tr("Y offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	rotation = addParameter( "rotation", tr("Rotation angle:"), Parameter::PDOUBLE, 0.0, -360.0, 360.0, true );
	opacity = addParameter( "opacity", tr("Opacity:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );

	reveal = addParameter( "reveal", tr("Letters:"), Parameter::PCHOICE, s.reveal, 0,
		QStringList() << tr("All at once") << tr("Typewriter") << tr("Letter by letter") << tr("Word by word") << tr("Line by line")
			<< tr("Flying letters") << tr("Decoding") << tr("Drawn outline") << tr("Bouncing letters"), false );
	seed = addParameter( "seed", tr("Variation:"), Parameter::PINT, s.seed, 0, 999, false );
	seed->dependsOn = "reveal";
	seed->shownFor << FLYING << DECODE;

	content = addParameter( "content", tr("Content:"), Parameter::PCHOICE, s.content, 0,
		QStringList() << tr("Text") << tr("Counter"), false );
	text->help = tr( "Counter: the # is replaced by the number (\"# €\", \"+# %\"). Without #, the text follows the number." );
	countFrom = addParameter( "countFrom", tr("Count from:"), Parameter::PINPUTDOUBLE, s.countFrom, -1000000000.0, 1000000000.0, false );
	countTo = addParameter( "countTo", tr("Count to:"), Parameter::PINPUTDOUBLE, s.countTo, -1000000000.0, 1000000000.0, false );
	decimals = addParameter( "decimals", tr("Decimals:"), Parameter::PINT, s.decimals, 0, 6, false );
	countDuration = addParameter( "countDuration", tr("Counting time:"), Parameter::PDOUBLE, 2.5, 0.1, 30.0, false, " s" );
	foreach ( Parameter *p, QList<Parameter*>() << countFrom << countTo << decimals << countDuration ) {
		p->dependsOn = "content";
		p->shownFor << TextSpec::COUNTER;
	}

	motion = addParameter( "motion", tr("Text movement:"), Parameter::PCHOICE, 0, 0,
		QStringList() << tr("Fixed") << tr("Scrolling"), false );
	window = addParameter( "window", tr("Window width:"), Parameter::PDOUBLE, s.window, 5.0, 200.0, false, "%" );
	window->help = tr( "Of the width of the picture. The text goes by in the box, which is this wide, and is only seen inside it." );
	scrollSpeed = addParameter( "scrollSpeed", tr("Scrolling speed:"), Parameter::PDOUBLE, 100.0, 10.0, 400.0, false, "%" );
	scrollRepeat = addBooleanParameter( "scrollRepeat", tr("Repeat the text"), s.repeat );
	separator = addParameter( "separator", tr("Separator:"), Parameter::PLINETEXT, s.separator, "", "", false );
	foreach ( Parameter *p, QList<Parameter*>() << window << scrollSpeed << scrollRepeat << separator ) {
		p->dependsOn = "motion";
		p->shownFor << 1;
	}

	boxShape = addParameter( "boxShape", tr("Box shape:"), Parameter::PCHOICE, s.boxShape, 0,
		QStringList() << tr("Rectangle") << tr("Rounded rectangle") << tr("Ellipse") << tr("Triangle") << tr("Diamond") << tr("Arrow") << tr("Star")
			<< tr("Speech bubble"), false );
	boxColor = addParameter( "boxColor", tr("Box color:"), Parameter::PRGBACOLOR, s.boxColor, "", "", false );
	boxColor->help = tr( "A box which is transparent is not drawn." );
	radius = addParameter( "radius", tr("Rounded corners:"), Parameter::PDOUBLE, s.radius, 0.0, 50.0, false, "%" );
	radius->dependsOn = "boxShape";
	radius->shownFor << ShapeSpec::ROUNDED << ShapeSpec::BUBBLE;
	tipX = addParameter( "tipX", tr("Pointer X:"), Parameter::PINPUTDOUBLE, s.tipX, -1000.0, 1000.0, false, "%" );
	tipY = addParameter( "tipY", tr("Pointer Y:"), Parameter::PINPUTDOUBLE, s.tipY, -1000.0, 1000.0, false, "%" );
	tipWidth = addParameter( "tipWidth", tr("Pointer width:"), Parameter::PDOUBLE, s.tipWidth, 5.0, 100.0, false, "%" );
	tipX->help = tr( "Where the pointer goes, from the center of the box, in percents of its width." );
	tipY->help = tr( "Where the pointer goes, from the center of the box, in percents of its height." );
	foreach ( Parameter *p, QList<Parameter*>() << tipX << tipY << tipWidth ) {
		p->dependsOn = "boxShape";
		p->shownFor << ShapeSpec::BUBBLE;
	}
	padding = addParameter( "padding", tr("Room around the text:"), Parameter::PDOUBLE, s.padding, 0.0, 300.0, false, "%" );
	padding->help = tr( "Of the size of the text." );
	minWidth = addParameter( "minWidth", tr("Minimum width:"), Parameter::PDOUBLE, s.minWidth, 0.0, 200.0, false, "%" );
	minHeight = addParameter( "minHeight", tr("Minimum height:"), Parameter::PDOUBLE, s.minHeight, 0.0, 200.0, false, "%" );
	borderSize = addParameter( "borderSize", tr("Border:"), Parameter::PDOUBLE, s.border, 0.0, 60.0, false );
	borderColor = addParameter( "borderColor", tr("Border color:"), Parameter::PRGBACOLOR, s.borderColor, "", "", false );
	boxShadow = addParameter( "boxShadow", tr("Box shadow:"), Parameter::PDOUBLE, s.boxShadow, 0.0, 50.0, false );

	animation = addParameter( "animation", tr("Animation:"), Parameter::PCHOICE, 0, 0, OverlayAnimation::names(), false );
	inDuration = addParameter( "inDuration", tr("Appearance:"), Parameter::PDOUBLE, 0.4, 0.0, 5.0, false, " s" );
	outDuration = addParameter( "outDuration", tr("Disappearance:"), Parameter::PDOUBLE, 0.4, 0.0, 5.0, false, " s" );
	delay = addParameter( "delay", tr("Delay:"), Parameter::PDOUBLE, 0.0, 0.0, 30.0, false, " s" );
	delay->help = tr( "The appearance starts this long after the beginning of the clip." );
}



QString GLOverlayText::labelText()
{
	if ( content->value.toInt() == TextSpec::COUNTER ) {
		TextSpec s;
		s.text = text->value.toString();
		s.countFrom = countFrom->value.toDouble();
		s.countTo = countTo->value.toDouble();
		s.decimals = decimals->value.toInt();
		QString number = QLocale().toString( s.countTo, 'f', qBound( 0, s.decimals, 6 ) );
		QString pattern = s.text.simplified();
		if ( pattern.contains( '#' ) )
			return pattern.replace( pattern.indexOf( '#' ), 1, number );
		return pattern.isEmpty() ? number : number + " " + pattern;
	}
	return text->value.toString().simplified();
}



void GLOverlayText::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" )
		ovdOffset = val;
	else if ( type == "pointer" )
		ovdTip = val;
}



GLOverlayText::Picture GLOverlayText::prepare( double pts, int W, int H, double sar, double fps )
{
	Picture pic;
	TextSpec &s = pic.spec;
	double xof = pic.xof = W * getParamValue( xOffset, pts ).toDouble() / 100.0;
	double yof = pic.yof = H * getParamValue( yOffset, pts ).toDouble() / 100.0;
	s.text = getParamValue( this->text ).toString();
	if ( s.text.contains( "##" ) ) {
		// the time of the film: hours, minutes, seconds and images
		double secs = pts / MICROSECOND;
		int hour = secs / 3600;
		int min = ( secs - ( hour * 3600 ) ) / 60;
		int sec = secs - ( hour * 3600 ) - ( min * 60 );
		int img = qRound( ( secs - ( hour * 3600 ) - ( min * 60 ) - sec ) * fps );
		s.text.replace( "##h##", QString( "%1" ).arg( hour ) );
		s.text.replace( "##hh##", QString( "%1" ).arg( hour, 2, 10, QChar( '0' ) ) );
		s.text.replace( "##m##", QString( "%1" ).arg( min ) );
		s.text.replace( "##mm##", QString( "%1" ).arg( min, 2, 10, QChar( '0' ) ) );
		s.text.replace( "##s##", QString( "%1" ).arg( sec ) );
		s.text.replace( "##ss##", QString( "%1" ).arg( sec, 2, 10, QChar( '0' ) ) );
		s.text.replace( "##i##", QString( "%1" ).arg( img ) );
		s.text.replace( "##ii##", QString( "%1" ).arg( img, 2, 10, QChar( '0' ) ) );
	}
	s.family = getParamValue( font ).toString();
	s.bold = getParamValue( bold ).toBool();
	s.italic = getParamValue( italic ).toBool();
	s.size = getParamValue( size, pts ).toDouble();
	s.color = getParamValue( textColor ).value<QColor>();
	s.accent = getParamValue( accentColor ).value<QColor>();
	s.align = getParamValue( align ).toInt();
	s.edge = getParamValue( edge ).toInt();
	s.spacing = getParamValue( spacing ).toDouble();
	s.drift = getParamValue( drift ).toDouble();
	s.shadow = getParamValue( shadow ).toDouble();
	s.outline = getParamValue( outline ).toDouble();
	s.outlineColor = getParamValue( outlineColor ).value<QColor>();
	s.reveal = getParamValue( reveal ).toInt();
	s.seed = getParamValue( seed ).toInt();
	s.content = getParamValue( content ).toInt();
	s.countFrom = getParamValue( countFrom ).toDouble();
	s.countTo = getParamValue( countTo ).toDouble();
	s.decimals = getParamValue( decimals ).toInt();
	s.scroll = getParamValue( motion ).toInt() == 1;
	s.repeat = getParamValue( scrollRepeat ).toBool();
	s.separator = getParamValue( separator ).toString();
	s.window = getParamValue( window ).toDouble();
	s.boxShape = getParamValue( boxShape ).toInt();
	s.radius = getParamValue( radius ).toDouble();
	s.tipX = getParamValue( tipX ).toDouble();
	s.tipY = getParamValue( tipY ).toDouble();
	s.tipWidth = getParamValue( tipWidth ).toDouble();
	s.boxColor = getParamValue( boxColor ).value<QColor>();
	s.border = getParamValue( borderSize ).toDouble();
	s.borderColor = getParamValue( borderColor ).value<QColor>();
	s.boxShadow = getParamValue( boxShadow ).toDouble();
	s.padding = getParamValue( padding ).toDouble();
	s.minWidth = getParamValue( minWidth ).toDouble();
	s.minHeight = getParamValue( minHeight ).toDouble();
	s.rotation = getParamValue( rotation, pts ).toDouble();

	// without a range (as a source filter), nothing moves
	double length = getLength() / MICROSECOND;
	double time = qMax( 0.0, (pts - getPosition() - getPositionOffset()) / MICROSECOND );
	double progress = length > 0 ? time / length : 0;

	int kind = pic.kind = getParamValue( animation ).toInt();
	OverlayAnimation::State &st = pic.st;
	st = OverlayAnimation::at( kind, time, length, getParamValue( inDuration ).toDouble(),
		getParamValue( outDuration ).toDouble(), getParamValue( delay ).toDouble() );
	// the letters appear over the time of the appearance, and leave in the same way
	bool letters = s.reveal != WHOLE && s.content == TextSpec::PLAIN && !s.scroll;
	double revealed = letters ? st.v : 1.0;
	s.zoom = qRound( st.zoom * 1000.0 ) / 1000.0;
	if ( s.scroll && s.content == TextSpec::PLAIN ) {
		// pixels of the picture at the speed of the tickers, from the start of the clip
		double speed = 280.0 * ( H / 1080.0 ) * getParamValue( scrollSpeed ).toDouble() / 100.0;
		s.scrolled = qRound( time * speed );
	}
	s.value = TextRenderer::counterValue( s, time, getParamValue( countDuration ).toDouble() );

	QPointF anchor = pic.anchor = QPointF( W / 2.0 + xof, H / 2.0 + yof );
	QString key = QString( "%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12|%13|%14|%15|%16|%17|%18|%19|%20|%21|%22|%23|%24|%25|%26|%27|%28|%29|%30" )
		.arg( s.text ).arg( s.family ).arg( (int)s.bold ).arg( (int)s.italic ).arg( s.size, 0, 'g', 10 ).arg( s.color.rgba() ).arg( s.accent.rgba() )
		.arg( s.align ).arg( s.spacing ).arg( s.drift ).arg( s.shadow ).arg( s.outline ).arg( s.outlineColor.rgba() ).arg( s.reveal )
		.arg( s.seed ).arg( s.content ).arg( s.countFrom, 0, 'g', 12 ).arg( s.countTo, 0, 'g', 12 ).arg( s.value, 0, 'g', 12 ).arg( s.decimals )
		.arg( (int)s.scroll ).arg( s.scrolled ).arg( (int)s.repeat ).arg( s.separator ).arg( s.window ).arg( s.boxShape )
		.arg( s.radius ).arg( s.boxColor.rgba() ).arg( s.border ).arg( s.borderColor.rgba() );
	key += QString( "|%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11" ).arg( s.boxShadow ).arg( s.padding ).arg( s.minWidth ).arg( s.minHeight )
		.arg( s.rotation, 0, 'g', 10 ).arg( s.zoom ).arg( W ).arg( H ).arg( sar )
		.arg( letters ? QString::number( revealed, 'g', 10 ) : QString() )
		// what the progress and the place change
		.arg( s.drift != 0 ? QString::number( progress, 'g', 10 ) : QString() );
	key += QString( "|%1|%2|%3" ).arg( s.tipX ).arg( s.tipY ).arg( s.tipWidth );
	if ( letters && ( s.reveal == FLYING || s.reveal == BOUNCE ) )
		key += QString( "|%1|%2" ).arg( anchor.x() ).arg( anchor.y() );

	if ( key != fullKey ) {
		full = TextRenderer::render( s, W, H, sar, revealed, progress, anchor, fullArea, fullLayout, &fullBox );
		fullKey = key;
	}

	QString shownKey = fullKey;
	if ( OverlayAnimation::isMask( kind ) || OverlayAnimation::isWipe( kind ) )
		shownKey += QString( "|%1|%2|%3" ).arg( kind ).arg( qRound( st.away * 1000 ) ).arg( qRound( st.reveal * 1000 ) );
	pic.key = shownKey;

	// from an edge: the box is at the side of the anchor, turned with the object
	QPointF shift;
	if ( s.edge != TextSpec::CENTER && fullBox.width() > 0 ) {
		ShapeSpec turned;
		turned.rotation = s.rotation;
		shift = ShapeRenderer::transform( turned, sar ).map( QPointF( ( s.edge == TextSpec::LEFT ? 0.5 : -0.5 ) * fullBox.width(), 0 ) );
	}
	pic.shift = fullShift = shift;

	// the picture is placed from the anchor
	QPointF center = anchor + shift;
	if ( OverlayAnimation::isSlide( kind ) && st.away > 0 ) {
		switch ( kind ) {
			case OverlayAnimation::SLIDELEFT: center.rx() -= ( center.x() + fullArea.width() / 2.0 ) * st.away; break;
			case OverlayAnimation::SLIDERIGHT: center.rx() += ( W - center.x() + fullArea.width() / 2.0 ) * st.away; break;
			case OverlayAnimation::SLIDETOP: center.ry() -= ( center.y() + fullArea.height() / 2.0 ) * st.away; break;
			default: center.ry() += ( H - center.y() + fullArea.height() / 2.0 ) * st.away; break;
		}
	}
	pic.where = center + fullArea.topLeft();
	pic.opacity = st.shown;
	return pic;
}




QImage GLOverlayText::pictureOf( const Picture &pic )
{
	QRect box = fullLayout.translated( -fullArea.topLeft() ).toAlignedRect();
	return OverlayAnimation::cut( full, box, pic.kind, pic.st );
}



bool GLOverlayText::paintPreview( QPainter &painter, double pts, int width, int height, QRect &drawn )
{
	Picture pic = prepare( pts, width, height, 1.0, 25.0 );
	QImage image = pictureOf( pic );
	painter.setOpacity( getParamValue( opacity, pts ).toDouble() * pic.opacity );
	painter.drawImage( pic.where, image );
	painter.setOpacity( 1.0 );
	drawn = QRectF( pic.where, QSizeF( image.size() ) ).toAlignedRect();
	return true;
}



bool GLOverlayText::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	double W = src->glWidth, H = src->glHeight, sar = src->glSAR;
	ovdReference = QSizeF( W, H );

	if ( !ovdOffset.isNull() ) {
		QPointF pos = ovdOffset.toPointF();
		if ( !xOffset->graph.keys.count() )
			xOffset->value = pos.x() * 100.0 / W;
		if ( !yOffset->graph.keys.count() )
			yOffset->value = pos.y() * 100.0 / H;
		ovdOffset = QVariant();
	}
	double xof = W * getParamValue( xOffset, pts ).toDouble() / 100.0;
	double yof = H * getParamValue( yOffset, pts ).toDouble() / 100.0;

	// the pointer of a bubble, where it was dragged: from the anchor, in pixels of the picture; the box is turned, the pointer with it
	if ( !ovdTip.isNull() ) {
		ShapeSpec turned;
		turned.rotation = getParamValue( rotation, pts ).toDouble();
		QPointF pos = ShapeRenderer::transform( turned, sar ).inverted().map( ovdTip.toPointF() - fullShift );
		if ( fullBox.width() > 0 && fullBox.height() > 0 ) {
			tipX->value = qBound( -1000.0, pos.x() * 100.0 / fullBox.width(), 1000.0 );
			tipY->value = qBound( -1000.0, pos.y() * 100.0 / fullBox.height(), 1000.0 );
		}
		ovdTip = QVariant();
	}

	Picture pic = prepare( pts, src->glWidth, src->glHeight, sar, p->getVideoFrameRate() );
	const TextSpec &s = pic.spec;
	QPointF anchor = pic.anchor;

	TitleEffect *e = (TitleEffect*)el[0];
	if ( pic.key != e->key ) {
		e->setImage( pictureOf( pic ), QPoint() );
		e->key = pic.key;
	}
	e->moveImage( pic.where );

	if ( ovdEnabled() ) {
		src->glOVD = FilterTransform::TRANSLATE;
		src->glOVDRect = fullLayout.translated( pic.shift );
		if ( s.boxShape == ShapeSpec::BUBBLE && fullBox.width() > 0 ) {
			ShapeSpec turned;
			turned.rotation = s.rotation;
			src->glOVD |= FilterTransform::POINTER;
			src->glOVDPoint = pic.shift + ShapeRenderer::transform( turned, sar ).map( QPointF( s.tipX * fullBox.width() / 100.0, s.tipY * fullBox.height() / 100.0 ) );
		}
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, xof, yof ) );
	}

	return e->set_float( "opacity", getParamValue( opacity, pts ).toDouble() * pic.opacity );
}



QList<Effect*> GLOverlayText::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new TitleEffect() );
	return list;
}



namespace {

// "#rrggbb.alpha", as the text effect of the first versions wrote its colors
QColor legacyColor( const QString &text, const QColor &fallback )
{
	QStringList parts = text.split( '.' );
	if ( parts.count() != 2 )
		return fallback;
	QColor c;
	c.setNamedColor( parts[0] );
	if ( !c.isValid() )
		return fallback;
	c.setAlpha( qBound( 0, parts[1].toInt(), 255 ) );
	return c;
}

void setValue( GLOverlayText *f, const QString &id, const QVariant &value )
{
	foreach ( Parameter *p, f->getParameters() ) {
		if ( p->id == id ) {
			p->value = value;
			return;
		}
	}
}

}



QSharedPointer<Filter> GLOverlayText::fromLegacyText( Filter *old )
{
	GLOverlayText *f = new GLOverlayText( "GLOverlayText", tr("Text") );
	QSharedPointer<Filter> result( f );
	f->setPosition( old->getPosition() );
	f->setPositionOffset( old->getPositionOffset() );
	f->setLength( old->getLength() );
	f->setSnap( old->getSnap() );
	f->setBypassed( old->isBypassed() );

	// what means the same, with its animation
	QString editor;
	foreach ( Parameter *op, old->getParameters() ) {
		if ( op->id == "editor" ) {
			editor = op->value.toString();
			continue;
		}
		foreach ( Parameter *np, f->getParameters() ) {
			if ( np->id == op->id && ( op->id == "opacity" || op->id == "xOffset" || op->id == "yOffset" || op->id == "animation"
				|| op->id == "inDuration" || op->id == "outDuration" ) ) {
				np->value = op->value;
				np->graph = op->graph;
			}
		}
	}

	// the settings, on the first line, then the text
	QStringList rows = editor.split( "\n" );
	while ( !rows.isEmpty() && rows.last().trimmed().isEmpty() )
		rows.takeLast();
	QStringList desc;
	if ( !rows.isEmpty() ) {
		desc = rows.first().split( "|" );
		rows.takeFirst();
	}
	setValue( f, "text", rows.join( "\n" ) );
	if ( desc.count() < 9 )
		return result;

	// The old effect drew on a picture of 1080 lines, then scaled it to the frame: its sizes are in units of those lines, which are the
	// units of the new one. The sizes of the text are in points, of the resolution of the screen it was used on.
	const double H = 1080, toUnits = 1;
	QFont font;
	font.fromString( desc[0] );
	double dpi = QImage( 1, 1, QImage::Format_ARGB32_Premultiplied ).logicalDpiY();
	double pixels = qMax( 1, desc[1].toInt() ) * ( dpi > 0 ? dpi : 96.0 ) / 72.0;
	setValue( f, "font", font.family() );
	setValue( f, "size", qBound( 0.5, pixels / H * 100.0, 60.0 ) );
	setValue( f, "bold", desc[2].toInt() != 0 );
	setValue( f, "italic", desc[3].toInt() != 0 );
	setValue( f, "textColor", legacyColor( desc[4], QColor( 255, 255, 255 ) ) );
	int align = desc[6].toInt();
	setValue( f, "align", align == 2 ? (int)TextSpec::CENTER : ( align == 3 ? (int)TextSpec::RIGHT : (int)TextSpec::LEFT ) );
	double outline = qMax( 0, desc[7].toInt() );
	if ( outline > 0 ) {
		// a line of that width, half of it outside the letters
		setValue( f, "outline", outline / 2.0 * toUnits );
		setValue( f, "outlineColor", legacyColor( desc[8], QColor( 0, 0, 0 ) ) );
	}

	QColor background = legacyColor( desc[5], QColor( 0, 0, 0, 0 ) );
	int arrowType = desc.count() > 11 ? desc[9].toInt() : 0, arrowSize = desc.count() > 11 ? desc[10].toInt() : 0;
	int arrowPos = desc.count() > 11 ? desc[11].toInt() : 0;
	int shape = 0, radius = 25, minW = 0, minH = 0, tipX = 30, tipY = 30, shadow = 0;
	double border = 0;
	QColor borderColor( 0, 0, 0 );
	if ( desc.count() >= 21 ) {
		shape = qBound( 0, desc[12].toInt(), 2 );
		radius = qBound( 0, desc[13].toInt(), 50 );
		border = qMax( 0, desc[14].toInt() );
		borderColor = legacyColor( desc[15], borderColor );
		minW = qBound( 0, desc[16].toInt(), 100 );
		minH = qBound( 0, desc[17].toInt(), 100 );
		tipX = qBound( -100, desc[18].toInt(), 100 );
		tipY = qBound( -100, desc[19].toInt(), 100 );
		shadow = qBound( 0, desc[20].toInt(), 50 );
	}

	// the room the old one gave to the text, and the size of its box
	QFont metricsFont( font.family() );
	metricsFont.setPixelSize( qMax( 4, qRound( pixels ) ) );
	metricsFont.setBold( desc[2].toInt() != 0 );
	metricsFont.setItalic( desc[3].toInt() != 0 );
	QFontMetricsF metrics( metricsFont );
	double margin = qMax( metrics.horizontalAdvance( "M" ) / 3.0, 3.0 );
	double textW = 0;
	foreach ( const QString &row, rows )
		textW = qMax( textW, metrics.horizontalAdvance( row ) );
	double textH = qMax( 1, rows.count() ) * metrics.lineSpacing();
	double side = outline / 2.0 + margin;
	double boxW = qMax( textW + 2 * side, minW * 1920.0 / 100.0 ), boxH = qMax( textH + 2 * side, minH * 1080.0 / 100.0 );
	if ( shape == 2 ) {
		boxW = qMax( boxW, ( textW + 2 * side ) * 1.4 );
		boxH = qMax( boxH, ( textH + 2 * side ) * 1.4 );
	}
	setValue( f, "padding", side / pixels * 100.0 );

	bool boxShown = background.alpha() > 0 || border > 0;
	if ( boxShown ) {
		setValue( f, "boxColor", background );
		setValue( f, "boxShape", shape == 2 ? (int)ShapeSpec::ELLIPSE : ( shape == 1 ? (int)ShapeSpec::ROUNDED : (int)ShapeSpec::RECTANGLE ) );
		setValue( f, "radius", (double)radius );
		setValue( f, "borderSize", border * toUnits );
		setValue( f, "borderColor", borderColor );
		setValue( f, "minWidth", (double)minW );
		setValue( f, "minHeight", (double)minH );
		setValue( f, "boxShadow", shadow * toUnits );
	}
	else if ( shadow > 0 )
		// without a box the shadow is the one of the letters
		setValue( f, "shadow", shadow * 0.4 * toUnits );

	if ( arrowType >= 1 && arrowType <= 5 && boxShown ) {
		double s = boxH * arrowSize / 100.0;
		QPointF apex;
		switch ( arrowType ) {
			case 1: apex = QPointF( -boxW / 2.0 - s, -boxH / 2.0 + boxH * qBound( 0, arrowPos, 100 ) / 100.0 ); break;
			case 2: apex = QPointF( boxW / 2.0 + s, -boxH / 2.0 + boxH * qBound( 0, arrowPos, 100 ) / 100.0 ); break;
			case 3: apex = QPointF( -boxW / 2.0 + boxW * qBound( 0, arrowPos, 100 ) / 100.0, -boxH / 2.0 - s ); break;
			case 4: apex = QPointF( -boxW / 2.0 + boxW * qBound( 0, arrowPos, 100 ) / 100.0, boxH / 2.0 + s ); break;
			default: apex = QPointF( tipX * 1920.0 / 100.0, tipY * 1080.0 / 100.0 );
		}
		setValue( f, "boxShape", (int)ShapeSpec::BUBBLE );
		// the pointer was drawn on a box with square corners unless it was made with rounded ones
		setValue( f, "radius", shape == 1 ? (double)radius : ( shape == 2 ? 50.0 : 0.0 ) );
		setValue( f, "tipX", qBound( -1000.0, apex.x() / boxW * 100.0, 1000.0 ) );
		setValue( f, "tipY", qBound( -1000.0, apex.y() / boxH * 100.0, 1000.0 ) );
		setValue( f, "tipWidth", qBound( 5.0, qMax( s, 4.0 ) / qMin( boxW, boxH ) * 100.0, 100.0 ) );
	}
	return result;
}
