
#include "grapheffectitem.h"


#define NORMALZ 1
#define SELECTEDZ 2
#define MINMOVE 20




// of the names under the pictures
static const int NAMEFLAGS = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap;

static QFont nameFont( QFont font = QFont() )
{
	font.setPixelSize( 11 );
	return font;
}



double GraphEffectItem::heightFor( const QString &name )
{
	QRect r = QFontMetrics( nameFont() ).boundingRect( QRect( 0, 0, ICONSIZEWIDTH, 1000 ), NAMEFLAGS, name );
	return ICONSIZEHEIGHT + r.height() + 2;
}



GraphEffectItem::GraphEffectItem( QString name, QString icon, int id, double height )
	: GraphItem( true ),
	mouseOffset( 0 ),
	moveStart( 0 ),
	marked( false ),
	bypassed( false ),
	marking( false )
{
	image = QImage( QString(":/images/icons/%1.png").arg( icon ) );
	// for a disabled effect
	greyImage = image.convertToFormat( QImage::Format_ARGB32 );
	for ( int y = 0; y < greyImage.height(); ++y ) {
		QRgb *line = (QRgb*)greyImage.scanLine( y );
		for ( int x = 0; x < greyImage.width(); ++x ) {
			int g = qGray( line[x] );
			line[x] = qRgba( g, g, g, qAlpha( line[x] ) );
		}
	}
	text = name;
	filterIndex = id;
	setRect( 0, 0, ICONSIZEWIDTH, height );
}



void GraphEffectItem::paint( QPainter *painter, const QStyleOptionGraphicsItem*, QWidget* )
{
	QRectF inside( 0, 0, ICONSIZEWIDTH, ICONSIZEHEIGHT );
	painter->save();
	painter->setRenderHints( QPainter::Antialiasing | QPainter::SmoothPixmapTransform );

	QPainterPath shape;
	shape.addRoundedRect( inside, 4, 4 );
	painter->save();
	painter->setClipPath( shape );
	if ( bypassed ) {
		painter->fillRect( inside, QColor( "#202020" ) );
		painter->setOpacity( 0.3 );
		painter->drawImage( inside, greyImage );
	}
	else
		painter->drawImage( inside, image );
	painter->restore();

	painter->setFont( nameFont( painter->font() ) );
	painter->setPen( bypassed ? QColor( "#808080" ) : QColor( "#e8e8e8" ) );
	painter->drawText( QRectF( 0, inside.bottom() + 1, inside.width(), rect().height() - inside.height() ), NAMEFLAGS, text );

	// Orange: marked. Red: selected and aimed by the Delete key. Blue: selected.
	QPen frame( QColor( "#555555" ), 1 );
	if ( marked )
		frame = QPen( QColor( 255, 170, 0 ), 2 );
	else if ( selected && scene() && ((Graph*)scene())->hasKeys() )
		frame = QPen( QColor( 255, 70, 70 ), 2 );
	else if ( selected )
		frame = QPen( QColor( 60, 150, 240 ), 2 );
	double inset = frame.widthF() / 2;
	painter->setPen( frame );
	painter->setBrush( Qt::NoBrush );
	painter->drawRoundedRect( inside.adjusted( inset, inset, -inset, -inset ), 4, 4 );

	// full when the effect is enabled, empty when it is not, on a disc which
	// keeps it readable on any picture
	QPointF dot = dotRect().center();
	painter->setPen( Qt::NoPen );
	painter->setBrush( QColor( 0, 0, 0, 160 ) );
	painter->drawEllipse( dot, 6.5, 6.5 );
	if ( bypassed ) {
		painter->setPen( QPen( QColor( "#b0b0b0" ), 1.5 ) );
		painter->setBrush( Qt::NoBrush );
	}
	else
		painter->setBrush( QColor( 90, 220, 90 ) );
	painter->drawEllipse( dot, 3.5, 3.5 );
	painter->restore();
}



void GraphEffectItem::setSelected( bool b )
{
	selected = b;
	if ( selected ) {
		setZValue( SELECTEDZ );
	}
	else {
		setZValue( NORMALZ );
	}
	update();
}



void GraphEffectItem::mousePressEvent( QGraphicsSceneMouseEvent *event )
{
	Graph *g = (Graph*)scene();

	// the dot only disables or enables: neither a selection nor a drag
	if ( event->button() == Qt::LeftButton && dotRect().contains( event->pos() ) ) {
		marking = true;
		g->toggleBypass( this );
		return;
	}

	marking = (event->buttons() & Qt::LeftButton) && (event->modifiers() & Qt::ControlModifier);
	if ( marking ) {
		g->toggleMark( this );
		return;
	}
	
	if ( event->buttons() & Qt::LeftButton ) {
		if ( event->buttons() & Qt::LeftButton ) {
			QDateTime old = lastTime;
			lastTime = QDateTime::currentDateTime();
			if ( old.msecsTo( lastTime ) <= qApp->doubleClickInterval() ) {
				g->itemDoubleClicked();
				return;
			}
		}
	}
	else if ( event->buttons() & Qt::RightButton ) {
		g->effectRightClick( this );
		return;
	}

	// the members first: selecting the effect can rebuild the graph, which deletes this item
	mouseFirstMove = true;
	moveStart = event->scenePos().y();
	mouseOffset = moveStart - y();
	g->clearMarks();
	g->itemSelected( this );
}



void GraphEffectItem::mouseMoveEvent( QGraphicsSceneMouseEvent *event )
{

	if ( marking )
		return;
	if ( mouseFirstMove && qAbs(event->scenePos().y() - moveStart) < MINMOVE )
		return;
	
	mouseFirstMove = false;
	Graph* g = (Graph*)scene();
	g->effectMoved( this, event->scenePos().y() - mouseOffset );
}



void GraphEffectItem::mouseReleaseEvent( QGraphicsSceneMouseEvent * )
{
	if ( marking || mouseFirstMove )
		return;

	Graph* g = (Graph*)scene();
	g->effectReleased( this );
}
