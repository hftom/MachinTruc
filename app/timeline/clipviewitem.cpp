#include "gui/hintbar.h"
#include <math.h>

#include <QApplication>
#include <QFileInfo>
#include <QMimeData>
#include <QCursor>

#include "gui/mimetypes.h"
#include "timeline.h"
#include "clipviewitem.h"

#include "clipeffectviewitem.h"
#include "muteicons.h"

#include <QStyleOptionGraphicsItem>
#include <QTimer>
#include <QVector>

#include "engine/audioanalysis.h"
#include "engine/thumbstrip.h"
#include "afx/audiovolume.h"
#include "vfx/gltitle.h"

// height of the waveform over thumbnails, for a clip 39 pixels high
#define WAVEHEIGHT 15
#define TITLEHEIGHT 13



bool ClipViewItem::showWaveforms = true;
bool ClipViewItem::showFilmstrip = true;
Filter *ClipViewItem::draggedFilter = NULL;
double ClipViewItem::draggedStart = 0;
double ClipViewItem::draggedLength = 0;



ClipViewItem::ClipViewItem( Clip *c, double scale ) : AbstractViewItem(),
	moveStartPosition( 0 ),
	moveStartLength( 0 ),
	moveResize( 0 ),
	firstMove( true ),
	multiMove( false ),
	allTracks( false ),
	altDrag( false ),
	transition( NULL )
{
	setData( DATAITEMTYPE, TYPECLIP );
	setZValue( ZCLIP );
	//setFlag( QGraphicsItem::ItemIsMovable, true );
	//setFlag(QGraphicsItem::ItemIsSelectable, true);
	//setFlag(QGraphicsItem::ItemIsFocusable, true);
	setAcceptHoverEvents(true);
	setAcceptDrops( true );
	// to only draw the exposed part of the waveforms
	setFlag( QGraphicsItem::ItemUsesExtendedStyleOption, true );
	 
	setClip( c );
	filename = clip->getSource()->getDisplayName();
	
	setCuts( clip->position(), clip->length(), scale );

	normalPen.setJoinStyle( Qt::MiterJoin );
	normalPen.setColor( "blue" );
	
	selectionPen.setJoinStyle( Qt::MiterJoin );
	selectionPen.setColor( "purple" );
	
	currentPen.setJoinStyle( Qt::MiterJoin );
	currentPen.setColor( "red" );

	QLinearGradient grad( QPointF(0, 0), QPointF(0, 1) );
	grad.setCoordinateMode( QGradient::ObjectBoundingMode );
	grad.setColorAt( 0, QColor(135,206,250,180) );
	grad.setColorAt( 1, QColor(0,0,89,180) );
	normalBrush = QBrush( grad );
	
	grad.setColorAt( 0, QColor(193,182,255,180) );
	grad.setColorAt( 1, QColor(44,0,44,180) );
	selectionBrush = QBrush( grad );
	
	grad.setColorAt( 0, QColor(255,182,193,180) );
	grad.setColorAt( 1, QColor(89,0,0,180) );
	currentBrush = QBrush( grad );
	
	grad.setColorAt( 1, "#2A2AA5" );
	grad.setColorAt( 0, "#000060" );
	titleNormalBrush = QBrush( grad );

	grad.setColorAt( 1, "#A000A0" );
	grad.setColorAt( 0, "#300030" );
	titleSelectionBrush = QBrush( grad );
	
	grad.setColorAt( 1, "brown" );
	grad.setColorAt( 0, "#600000" );
	titleCurrentBrush = QBrush( grad );
	
	setPen( normalPen );
	setBrush( normalBrush );
	
	lastTime = QDateTime::currentDateTime();
}



ClipViewItem::~ClipViewItem()
{
	/*if ( transition ) {
		delete transition;
	}*/
}



void ClipViewItem::updateTransition( double len )
{
	if ( len == 0 ) {
		if ( transition ) {
			delete transition;
			transition = NULL;
		}
	}
	else {
		if ( !transition ) {
			transition = new TransitionViewItem( parentItem(), position, len, scaleFactor );
		}
		else
			transition->setGeometry( position, len );
	}
}



bool ClipViewItem::setThumb( ThumbRequest res )
{
	bool isStart = false;
	if ( res.thumbPTS == clip->start() ) {
		if ( clip->getSpeed() < 0 )
			endThumb = res.thumb;
		else {
			isStart = true;
			startThumb = res.thumb;
		}
	}
	else if ( res.thumbPTS == clip->start() + (clip->length() * qAbs(clip->getSpeed())) - clip->getProfile().getVideoFrameDuration() ) {
		if ( clip->getSpeed() < 0 ) {
			isStart = true;
			startThumb = res.thumb;
		}
		else
			endThumb = res.thumb;
	}
	update();
	
	return isStart;
}



void ClipViewItem::updateLater()
{
	static QTimer *timer = NULL;
	if ( !timer && scene() ) {
		timer = new QTimer( scene() );
		timer->setSingleShot( true );
		timer->setInterval( 500 );
		QObject::connect( timer, SIGNAL(timeout()), scene(), SLOT(update()) );
	}
	if ( timer && !timer->isActive() )
		timer->start();
}



// Images along the clip, from the strip of the file. The exact first and
// last ones are drawn over it.
void ClipViewItem::drawFilmstrip( QPainter *painter, const QRectF &inside, const QRectF &exposed )
{
	Source *source = clip->getSource();
	InputBase::InputType type = source->getType();
	QSharedPointer<const ThumbStrip> strip;
	QImage still;
	double tileWidth;

	if ( type == InputBase::IMAGE ) {
		still = startThumb;
		if ( still.isNull() )
			return;
		tileWidth = inside.height() * still.width() / still.height();
	}
	else if ( type == InputBase::FFMPEG && source->getProfile().hasVideo() ) {
		strip = ThumbStripCache::instance()->get( source->getFileName() );
		if ( !strip || !strip->complete )
			updateLater();
		if ( !strip || strip->times.empty() )
			return;
		QImage first = strip->image( 0 );
		if ( first.isNull() )
			return;
		tileWidth = inside.height() * first.width() / first.height();
	}
	else
		return;

	if ( tileWidth < 2 )
		return;
	double speed = clip->getSpeed();
	double used = length * qAbs( speed );
	int from = qMax( 0, (int)((exposed.left() - inside.left()) / tileWidth) );
	int to = (int)((qMin( exposed.right(), inside.right() ) - inside.left()) / tileWidth);
	painter->save();
	painter->setClipRect( inside, Qt::IntersectClip );
	painter->setRenderHint( QPainter::SmoothPixmapTransform );
	for ( int k = from; k <= to; ++k ) {
		QRectF tile( inside.left() + k * tileWidth, inside.top(), tileWidth, inside.height() );
		if ( strip ) {
			// the image of the middle of the tile
			double t = qBound( 0.0, (k + 0.5) * tileWidth * scaleFactor, length ) * qAbs( speed );
			if ( speed < 0 )
				t = used - t;
			painter->drawImage( tile, strip->image( strip->indexAt( clip->start() + t ) ) );
		}
		else
			painter->drawImage( tile, still );
	}
	painter->restore();
}



// The sound of the source with the volume and fades of the clip, not the other effects.
void ClipViewItem::drawWaveform( QPainter *painter, const QRectF &exposed )
{
	Source *source = clip->getSource();
	InputBase::InputType type = source->getType();
	if ( type != InputBase::FFMPEG || !source->getProfile().hasAudio() )
		return;

	QSharedPointer<const AnalysisData> data = AudioAnalysisCache::instance()->get( source->getFileName() );
	if ( !data ) {
		updateLater();
		return;
	}
	if ( !data->valid || data->wavePeak.empty() )
		return;

	QRectF r = rect();
	// over the thumbnails if there are some, otherwise all the room under the title
	double height = source->getProfile().hasVideo() ? qMax( (double)WAVEHEIGHT, r.height() * WAVEHEIGHT / 39.0 ) : r.height() - TITLEHEIGHT;
	QRectF area( r.left() + 1, r.bottom() - height, r.width() - 1, height );
	int first = qMax( (int)area.left(), (int)exposed.left() - 1 );
	int last = qMin( (int)area.right(), (int)exposed.right() + 1 );
	if ( last < first || height < 4 )
		return;

	// volume and fades of the clip and of its source
	QList< QSharedPointer<AudioFilter> > filters = source->audioFilters.copy();
	filters.append( clip->audioFilters.copy() );
	QList<AudioVolume*> volumes;
	QList<bool> ofSource;
	for ( int i = 0; i < filters.count(); ++i ) {
		AudioVolume *v = dynamic_cast<AudioVolume*>( filters[i].data() );
		if ( v && !v->isBypassed() ) {
			volumes << v;
			ofSource << (i < source->audioFilters.count());
		}
	}

	painter->save();
	// cut: what would be heard, faint
	Timeline *timeline = (Timeline*)scene();
	if ( timeline && timeline->clipMuted( clip, false ) )
		painter->setOpacity( 0.3 );
	painter->fillRect( QRectF( first, area.top(), last - first + 1, area.height() ), QColor( 0, 0, 0, 130 ) );
	painter->setRenderHint( QPainter::Antialiasing, false );

	double speed = clip->getSpeed();
	double used = length * qAbs( speed );
	int count = data->wavePeak.size();
	QVector<QLineF> peaks, levels, loud;
	for ( int x = first; x <= last; ++x ) {
		// part of the timeline covered by this column
		double t0 = qMax( 0.0, (x - 0.5) * scaleFactor ), t1 = qMin( length, (x + 0.5) * scaleFactor );
		if ( t1 <= t0 )
			continue;
		// and the same part in the file
		double s0 = t0 * qAbs( speed ), s1 = t1 * qAbs( speed );
		if ( speed < 0 ) {
			double tmp = used - s1;
			s1 = used - s0;
			s0 = tmp;
		}
		int i0 = qBound( 0, (int)((clip->start() + s0 - data->firstPts) / AnalysisData::waveDuration()), count - 1 );
		int i1 = qBound( i0 + 1, (int)ceil( (clip->start() + s1 - data->firstPts) / AnalysisData::waveDuration() ), count );
		int peak = 0;
		double sum = 0;
		for ( int i = i0; i < i1; ++i ) {
			peak = qMax( peak, (int)data->wavePeak[i] );
			sum += (double)data->waveRms[i] * data->waveRms[i];
		}

		double gain = 1.0;
		double pts = position + (t0 + t1) / 2.0;
		for ( int i = 0; i < volumes.count(); ++i ) {
			AudioVolume *v = volumes[i];
			double from = v->getPosition() + v->getPositionOffset();
			if ( ofSource[i] && v->getLength() <= 0 )
				gain *= v->gainAt( pts );
			else if ( v == draggedFilter ) {
				if ( pts >= draggedStart && pts <= draggedStart + draggedLength && draggedLength > 0 )
					gain *= v->gainAt( from + (pts - draggedStart) * v->getLength() / draggedLength );
			}
			else if ( pts >= from && pts <= from + v->getLength() )
				gain *= v->gainAt( pts );
		}
		// values are square roots of amplitudes
		double scale = sqrt( qMax( 0.0, gain ) ) * area.height() / 255.0;
		double hp = qMin( area.height(), peak * scale );
		double hr = qMin( area.height(), sqrt( sum / (i1 - i0) ) * scale );
		double bottom = area.bottom(), column = x + 0.5;
		if ( hp >= 0.5 ) {
			// red when the sound reaches full scale
			double amplitude = peak / 255.0 * (peak / 255.0) * gain;
			(amplitude >= 0.97 ? loud : peaks) << QLineF( column, bottom - hp, column, bottom );
		}
		if ( hr >= 0.5 )
			levels << QLineF( column, bottom - hr, column, bottom );
	}

	painter->setPen( QPen( QColor( 120, 190, 230 ), 1 ) );
	painter->drawLines( peaks );
	painter->setPen( QPen( QColor( 240, 90, 70 ), 1 ) );
	painter->drawLines( loud );
	painter->setPen( QPen( QColor( 210, 240, 255 ), 1 ) );
	painter->drawLines( levels );
	painter->restore();
}



void ClipViewItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget )
{
	QGraphicsRectItem::paint( painter, option, widget );

	QRectF inside = rect();
	inside.moveLeft( inside.x() + 1 );
	inside.moveTop( inside.y() + 1 );
	inside.setWidth( inside.width() - 2 );
	inside.setHeight( inside.height() - 2 );
	QString label = QFileInfo(filename).fileName();
	if ( clip->getSource()->getType() == InputBase::TIMELINE ) {
		// another timeline: named as its tab, over a tint
		label = clip->getSource()->getDisplayName();
		painter->fillRect( inside, QColor( 0, 170, 150, 70 ) );
	}
	if ( clip->getSource()->getType() == InputBase::GLSL ) {
		for ( int i = 0; i < clip->videoFilters.count(); ++i ) {
			GLTitle *title = dynamic_cast<GLTitle*>( clip->videoFilters.at( i ).data() );
			if ( title ) {
				label = title->titleText();
				break;
			}
		}
	}
	QRectF r = painter->boundingRect( inside, Qt::AlignHCenter, label );
	if ( r.width() > inside.width() ) {
		r.setX( inside.x() );
		r.setWidth( inside.width() );
	}

	// draw thumbs
	painter->setRenderHint( QPainter::SmoothPixmapTransform );
#if QT_VERSION < 0x050000
	inside.setWidth( inside.width() + 1 );
#endif
	inside.setHeight( inside.height() + 1 );
	qreal w = inside.width();
	if ( showFilmstrip && w > 1 )
		drawFilmstrip( painter, inside, option->exposedRect );
	if ( !endThumb.isNull() && w > 1 ) {
		QRectF src = endThumb.rect();
		QRectF ir( inside ); 
		ir.setWidth( ir.height() * src.width() / src.height() );
		if ( ir.width() > w ) {
			src.setX( (ir.width() - w) * src.height() / ir.height() );
			painter->drawImage( inside, endThumb, src );
		}
		else {
			ir.moveLeft( w - ir.width() );
			painter->drawImage( ir, endThumb );
		}
	}
	if ( !startThumb.isNull() && w > 1 ) {
		QRectF src = startThumb.rect();
		QRectF ir( inside ); 
		ir.setWidth( ir.height() * src.width() / src.height() );
		if ( ir.width() > w ) {
			src.setWidth( src.width() - (ir.width() - w) * src.height() / ir.height() );
			painter->drawImage( inside, startThumb, src );
		}
		else
			painter->drawImage( ir, startThumb );
	}

	Timeline *timeline = (Timeline*)scene();
	bool pictureCut = timeline && timeline->clipMuted( clip, true );
	bool soundCut = timeline && timeline->clipMuted( clip, false );
	// the picture which is not shown: dark, over the thumbnails
	if ( pictureCut && w > 1 )
		painter->fillRect( inside, QColor( 20, 20, 20, 170 ) );

	if ( showWaveforms )
		drawWaveform( painter, option->exposedRect );
	
	// draw title
	painter->setPen( QColor(0,0,0,0) );
	if (selected == 2) {
		painter->setBrush( titleCurrentBrush );
	}
	else if ( selected == 1)
		painter->setBrush( titleSelectionBrush );
	else
		painter->setBrush( titleNormalBrush );
	
	if ( r.width() > 0 ) {
		painter->drawRect( r );
		painter->setPen( QColor(255,255,255) );
		painter->setFont( QFont( "Sans", 8 ) );
		painter->drawText( r, Qt::AlignHCenter, label );
	}

	// what is cut, at the right of the title
	if ( (pictureCut || soundCut) && inside.height() > 2 * TITLEHEIGHT ) {
		double size = TITLEHEIGHT;
		double x = inside.right() - 2;
		painter->setBrush( QColor( 0, 0, 0, 150 ) );
		painter->setPen( Qt::NoPen );
		if ( pictureCut ) {
			x -= size;
			QRectF box( x, inside.top() + 1, size, size );
			if ( box.left() > inside.left() ) {
				painter->drawRoundedRect( box, 2, 2 );
				MuteIcons::eye( painter, box.adjusted( 1, 1, -1, -1 ), QColor( 255, 255, 255 ) );
				MuteIcons::cut( painter, box.adjusted( 1, 1, -1, -1 ) );
			}
		}
		if ( soundCut ) {
			x -= size + 1;
			QRectF box( x, inside.top() + 1, size, size );
			if ( box.left() > inside.left() ) {
				painter->drawRoundedRect( box, 2, 2 );
				MuteIcons::speaker( painter, box.adjusted( 1, 1, -1, -1 ), true, QColor( 255, 255, 255 ) );
				MuteIcons::cut( painter, box.adjusted( 1, 1, -1, -1 ) );
			}
		}
	}
}



void ClipViewItem::setSelected( int i )
{
	selected = i;
	if ( selected == 2 ) {
		setZValue( ZCLIPCURRENT );
		setBrush( currentBrush );
		setPen( currentPen );
	}
	else if ( selected == 1 ) {
		setZValue( ZCLIPSELECTED );
		setBrush( selectionBrush );
		setPen( selectionPen );
	}
	else {
		setZValue( ZCLIP );
		setPen( normalPen );
		setBrush( normalBrush );
	}
	update();
}



void ClipViewItem::mousePressEvent( QGraphicsSceneMouseEvent *event )
{
	// another button during a drag must not stop it
	if ( event->button() != Qt::LeftButton && (event->buttons() & Qt::LeftButton) )
		return;
	((Timeline*)scene())->dragStarts();

	if ( event->buttons() & Qt::LeftButton ) {
		QDateTime old = lastTime;
		lastTime = QDateTime::currentDateTime();
		if ( old.msecsTo( lastTime ) <= qApp->doubleClickInterval() ) {
			Timeline *t = (Timeline*)scene();
			t->clipDoubleClicked();
		}
	}
	else if ( event->buttons() & Qt::RightButton ) {
		Timeline* t = (Timeline*)scene();
		// nothing else: the menu selects, and may delete the clip
		firstMove = true;
		t->clipRightClick( this );
		return;
	}
	
	firstMove = true;
	altDrag = event->modifiers() & Qt::AltModifier;
	multiMove = event->modifiers() & Qt::ShiftModifier;
	// Ctrl+Shift: all tracks
	allTracks = multiMove && (event->modifiers() & Qt::ControlModifier);
	if ( event->pos().x() < SNAPWIDTH ) {
		moveResize = 1;
		moveStartLength = length;
		moveStartPosition = position;
	}
	else if ( event->pos().x() > rect().width() - SNAPWIDTH ) {
		moveResize = 2;
		moveStartLength = length;
		moveStartPosition = position;
	}
	else {
		moveResize = 0;
		moveStartPosition = position;
	}		
	moveStartMouse = event->scenePos();
	Timeline* t = (Timeline*)scene();
	t->itemSelected( this, (event->modifiers() & Qt::ControlModifier) && !allTracks );
}



void ClipViewItem::mouseMoveEvent( QGraphicsSceneMouseEvent *event )
{
	// Ctrl is part of the move of all tracks
	bool unsnap = (event->modifiers() & Qt::ControlModifier) && !allTracks;
	if ( firstMove && !unsnap && fabs( event->scenePos().x() - moveStartMouse.x() ) < SNAPWIDTH )
		return;
	
	Timeline* t = (Timeline*)scene();
	firstMove = false;
	if ( altDrag && moveResize )
		t->clipItemCanRoll( this, moveResize, event->scenePos(), moveStartMouse, unsnap );
	else if ( altDrag )
		t->clipItemSlip( this, event->scenePos(), moveStartMouse );
	// with Shift, what follows the clip stays with its end
	else if ( moveResize && multiMove )
		t->clipItemCanTrim( this, moveResize, event->scenePos(), moveStartLength, moveStartMouse, unsnap, allTracks );
	else if ( moveResize )
		t->clipItemCanResize( this, moveResize, event->scenePos(), moveStartPosition, moveStartLength, moveStartMouse, unsnap );
	else
		t->clipItemCanMove( this, event->scenePos(), moveStartPosition, moveStartMouse, unsnap, multiMove, allTracks && !moveResize );
}



void ClipViewItem::mouseReleaseEvent( QGraphicsSceneMouseEvent *event )
{
	Q_UNUSED( event );
	
	if ( firstMove )
		return;
	Timeline* t = (Timeline*)scene();
	if ( altDrag && moveResize )
		t->clipItemRolled( this, moveResize );
	else if ( altDrag )
		t->clipItemSlipped( this );
	else if ( moveResize && multiMove )
		t->clipItemTrimmed( this, moveResize, allTracks );
	else if ( moveResize )
		t->clipItemResized( this, moveResize );
	else
		t->clipItemMoved( this, moveStartMouse, multiMove, allTracks );
}



void ClipViewItem::hoverMoveEvent( QGraphicsSceneHoverEvent *event )
{
	bool edge = event->pos().x() < SNAPWIDTH || event->pos().x() > rect().width() - SNAPWIDTH;
	if ( edge ) {
		setCursor( QCursor(Qt::SplitHCursor) );
	}
	else {
		setCursor( QCursor(Qt::PointingHandCursor) );
	}
	((Timeline*)scene())->hover( edge ? HintBar::CLIPEDGE : HintBar::CLIP );
}



void ClipViewItem::hoverLeaveEvent( QGraphicsSceneHoverEvent *event )
{
	Q_UNUSED( event );
	((Timeline*)scene())->hover( HintBar::NONE );
}



void ClipViewItem::dragEnterEvent( QGraphicsSceneDragDropEvent *event )
{
	const QMimeData *mimeData = event->mimeData();
	if ( mimeData->formats().contains( MIMETYPEEFFECT ) ) {
		QString t = mimeData->data( MIMETYPEEFFECT ).data();
		event->accept();
	}
	else
		event->ignore();
}



void ClipViewItem::dropEvent( QGraphicsSceneDragDropEvent *event )
{
	const QMimeData *mimeData = event->mimeData();
	if ( mimeData->formats().contains( MIMETYPEEFFECT ) ) {
		QString t = mimeData->data( MIMETYPEEFFECT ).data();
		Timeline* tm = (Timeline*)scene();
		tm->addFilter( this, t );
		event->accept();
	}
}
