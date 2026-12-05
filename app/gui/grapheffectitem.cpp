
#include "grapheffectitem.h"


#define NORMALZ 1
#define SELECTEDZ 2
#define MINMOVE 20




GraphEffectItem::GraphEffectItem( QString name, QString icon, int id, bool isSource )
	: GraphItem( true ),
	mouseOffset( 0 ),
	moveStart( 0 ),
	marked( false ),
	bypassed( false ),
	marking( false )
{
	isSourceEffect = isSource;
	image = QImage( QString(":/images/icons/%1.png").arg( icon ) );
	text = name;
	filterIndex = id;
	textPen.setColor( "white" );
	backPen.setColor( QColor(0,0,0,0) );
	if (isSourceEffect) {
		backBrush = QBrush( QColor(0,0,128,180) );
	}
	else {
		backBrush = QBrush( QColor(0,0,0,180) );
	}
	selectedBrush = QBrush( QColor(128,0,0,180) );
	setRect( 0, 0, ICONSIZEWIDTH, ICONSIZEHEIGHT );
}



void GraphEffectItem::paint( QPainter *painter, const QStyleOptionGraphicsItem*, QWidget* )
{
	QRectF inside = rect();
	painter->drawImage( inside, image );
	painter->setPen( backPen );
	if ( selected )
		painter->setBrush( selectedBrush );
	else
		painter->setBrush( backBrush );
	painter->drawRect( inside );
	if ( bypassed )
		painter->fillRect( inside, QColor( 70, 70, 70, 190 ) );
	painter->setPen( bypassed ? QPen( QColor( 150, 150, 150 ) ) : textPen );
	painter->drawText( inside, Qt::AlignCenter | Qt::TextWordWrap, text );
	// full when the effect is enabled, empty when it is not
	painter->save();
	painter->setRenderHint( QPainter::Antialiasing );
	painter->setPen( QPen( bypassed ? QColor( 170, 170, 170 ) : QColor( 0, 0, 0 ), 1.5 ) );
	painter->setBrush( bypassed ? QBrush( Qt::NoBrush ) : QBrush( QColor( 90, 220, 90 ) ) );
	painter->drawEllipse( dotRect().adjusted( 3, 3, -3, -3 ) );
	painter->restore();
	if ( selected && scene() && ((Graph*)scene())->hasKeys() ) {
		painter->setPen( QPen( QColor( 255, 80, 80 ), 2 ) );
		painter->setBrush( Qt::NoBrush );
		painter->drawRect( inside.adjusted( 1, 1, -1, -1 ) );
	}
	if ( marked ) {
		painter->setPen( QPen( QColor( 255, 170, 0 ), 3 ) );
		painter->setBrush( Qt::NoBrush );
		painter->drawRect( inside.adjusted( 1.5, 1.5, -1.5, -1.5 ) );
	}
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

	g->clearMarks();
	g->itemSelected( this );
	
	mouseFirstMove = true;
	moveStart = event->scenePos().y();
	mouseOffset = moveStart - y();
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
