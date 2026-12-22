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
#include "vfx/glcredits.h"
#include "vfx/glsubtitles.h"
#include "vfx/overlaytext.h"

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
	dragging( false ),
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

	// drawn by paint()
	setPen( Qt::NoPen );
	setBrush( Qt::NoBrush );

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
	else if ( res.thumbPTS == clip->start() + clip->sourceLength() - clip->getProfile().getVideoFrameDuration() ) {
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
	bool reversed = clip->getSpeed() < 0;
	double used = clip->sourceLength( length );
	int from = qMax( 0, (int)((exposed.left() - inside.left()) / tileWidth) );
	int to = (int)((qMin( exposed.right(), inside.right() ) - inside.left()) / tileWidth);
	painter->save();
	painter->setClipRect( inside, Qt::IntersectClip );
	painter->setRenderHint( QPainter::SmoothPixmapTransform );
	for ( int k = from; k <= to; ++k ) {
		QRectF tile( inside.left() + k * tileWidth, inside.top(), tileWidth, inside.height() );
		if ( strip ) {
			// the image of the middle of the tile
			double t = clip->sourceLength( qBound( 0.0, (k + 0.5) * tileWidth * scaleFactor, length ) );
			if ( reversed )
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
	// the lines have square ends, which go beyond the clip by half a pixel: under the frame of the state, they would be seen
	painter->setClipRect( rect(), Qt::IntersectClip );
	// cut: what would be heard, faint
	Timeline *timeline = (Timeline*)scene();
	if ( timeline && timeline->clipMuted( clip, false ) )
		painter->setOpacity( 0.3 );
	painter->fillRect( QRectF( first, area.top(), last - first + 1, area.height() ), QColor( 0, 0, 0, 130 ) );
	painter->setRenderHint( QPainter::Antialiasing, false );

	bool reversed = clip->getSpeed() < 0;
	double used = clip->sourceLength( length );
	int count = data->wavePeak.size();
	QVector<QLineF> peaks, levels, loud;
	for ( int x = first; x <= last; ++x ) {
		// part of the timeline covered by this column
		double t0 = qMax( 0.0, (x - 0.5) * scaleFactor ), t1 = qMin( length, (x + 0.5) * scaleFactor );
		if ( t1 <= t0 )
			continue;
		// and the same part in the file
		double s0 = clip->sourceLength( t0 ), s1 = clip->sourceLength( t1 );
		if ( reversed ) {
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



void ClipViewItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget * )
{
	const QRectF all = rect();
	if ( all.width() < 1 )
		return;
	// the clips are drawn as rounded plates; the space which the next one leaves (the clips are a pixel apart) is the dark of the track
	const double radius = qMin( 4.0, all.width() / 2.0 );
	QPainterPath plate;
	plate.addRoundedRect( all, radius, radius );
	painter->setRenderHint( QPainter::Antialiasing );

	Timeline *timeline = (Timeline*)scene();
	bool pictureCut = timeline && timeline->clipMuted( clip, true );
	bool soundCut = timeline && timeline->clipMuted( clip, false );

	painter->save();
	painter->setClipPath( plate );
	// the color of the plate tells what the clip is, and is far from the one of the track where there are no thumbnails
	QColor top( 76, 116, 184 ), bottom( 42, 68, 122 );
	switch ( clip->getSource()->getType() ) {
		case InputBase::FFMPEG:
			// a sound alone
			if ( !clip->getSource()->getProfile().hasVideo() ) {
				top = QColor( 62, 148, 124 );
				bottom = QColor( 32, 88, 74 );
			}
			break;
		case InputBase::IMAGE: top = QColor( 168, 124, 66 ); bottom = QColor( 104, 72, 38 ); break;
		case InputBase::GLSL: top = QColor( 128, 90, 178 ); bottom = QColor( 74, 50, 116 ); break;
		case InputBase::TIMELINE: top = QColor( 52, 150, 160 ); bottom = QColor( 28, 88, 98 ); break;
		default: break;
	}
	QLinearGradient base( all.topLeft(), all.bottomLeft() );
	base.setColorAt( 0, top );
	base.setColorAt( 1, bottom );
	painter->fillRect( all, base );

	QRectF inside = all;
	QString label = QFileInfo(filename).fileName();
	// another timeline: named as its tab
	if ( clip->getSource()->getType() == InputBase::TIMELINE )
		label = clip->getSource()->getDisplayName();
	if ( clip->getSource()->getType() == InputBase::GLSL ) {
		for ( int i = 0; i < clip->videoFilters.count(); ++i ) {
			GLCredits *credits = dynamic_cast<GLCredits*>( clip->videoFilters.at( i ).data() );
			if ( credits ) {
				label = credits->labelText();
				break;
			}
			GLSubtitles *subtitles = dynamic_cast<GLSubtitles*>( clip->videoFilters.at( i ).data() );
			if ( subtitles ) {
				label = subtitles->labelText();
				break;
			}
			// the first text of the clip, which may be the only thing it says
			GLOverlayText *words = dynamic_cast<GLOverlayText*>( clip->videoFilters.at( i ).data() );
			if ( words && !words->labelText().isEmpty() ) {
				label = words->labelText();
				break;
			}
		}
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

	// the picture which is not shown: dark, over the thumbnails
	if ( pictureCut && w > 1 )
		painter->fillRect( inside, QColor( 20, 20, 20, 170 ) );

	if ( showWaveforms )
		drawWaveform( painter, option->exposedRect );

	// a veil from the top, for the title to be read over any picture, and a light edge
	QLinearGradient veil( all.topLeft(), QPointF( all.left(), all.top() + 24 ) );
	veil.setColorAt( 0, QColor( 0, 0, 0, 170 ) );
	veil.setColorAt( 1, QColor( 0, 0, 0, 0 ) );
	painter->fillRect( QRectF( all.left(), all.top(), all.width(), qMin( 24.0, all.height() ) ), veil );
	painter->setPen( QColor( 255, 255, 255, 60 ) );
	painter->drawLine( QPointF( all.left() + radius, all.top() + 0.5 ), QPointF( all.right() - radius, all.top() + 0.5 ) );

	// what is cut, at the right of the title
	bool badges = (pictureCut || soundCut) && all.height() > 2 * TITLEHEIGHT;
	const double size = TITLEHEIGHT - 2;
	double badgesWidth = badges ? (pictureCut ? size + 2 : 0) + (soundCut ? size + 2 : 0) : 0;

	// the title, at the start of the clip, with a shadow
	QFont font( "Sans", 8 );
	font.setBold( selected != 0 );
	painter->setFont( font );
	QString shown = painter->fontMetrics().elidedText( label, Qt::ElideMiddle, qMax( 0, (int)(all.width() - badgesWidth - 14) ) );
	QRectF text( all.left() + 7, all.top() + 3, all.width() - badgesWidth - 12, TITLEHEIGHT );
	if ( !shown.isEmpty() && text.width() > 0 ) {
		painter->setPen( QColor( 0, 0, 0, 190 ) );
		painter->drawText( text.translated( 1, 1 ), Qt::AlignLeft | Qt::AlignVCenter, shown );
		painter->setPen( QColor( 255, 255, 255 ) );
		painter->drawText( text, Qt::AlignLeft | Qt::AlignVCenter, shown );
	}

	if ( badges ) {
		double x = all.right() - 4;
		painter->setPen( Qt::NoPen );
		painter->setBrush( QColor( 0, 0, 0, 150 ) );
		for ( int kind = 0; kind < 2; ++kind ) {
			bool video = kind == 0;
			if ( !(video ? pictureCut : soundCut) )
				continue;
			x -= size;
			QRectF box( x, all.top() + 3, size, size );
			if ( box.left() > all.left() ) {
				painter->drawRoundedRect( box, 3, 3 );
				if ( video )
					MuteIcons::eye( painter, box.adjusted( 1, 1, -1, -1 ), QColor( 255, 255, 255 ) );
				else
					MuteIcons::speaker( painter, box.adjusted( 1, 1, -1, -1 ), true, QColor( 255, 255, 255 ) );
				MuteIcons::cut( painter, box.adjusted( 1, 1, -1, -1 ) );
			}
			x -= 2;
		}
	}
	painter->restore();

	// the state, outside everything: orange around the selected clips (as the effects), red around the current one; a faint line otherwise
	painter->setBrush( Qt::NoBrush );
	if ( selected != 0 ) {
		painter->setPen( QPen( selected == 2 ? QColor( 235, 40, 40 ) : QColor( 255, 128, 0 ), 2 ) );
		QPainterPath frame;
		frame.addRoundedRect( all.adjusted( 1, 1, -1, -1 ), qMax( 0.0, radius - 1 ), qMax( 0.0, radius - 1 ) );
		painter->drawPath( frame );
	}
	else {
		painter->setPen( QPen( QColor( 255, 255, 255, 70 ), 1 ) );
		QPainterPath frame;
		frame.addRoundedRect( all.adjusted( 0.5, 0.5, -0.5, -0.5 ), radius, radius );
		painter->drawPath( frame );
	}
}



void ClipViewItem::setSelected( int i )
{
	selected = i;
	if ( selected == 2 ) {
		setZValue( ZCLIPCURRENT );
	}
	else if ( selected == 1 ) {
		setZValue( ZCLIPSELECTED );
	}
	else {
		setZValue( ZCLIP );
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
	dragging = true;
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
	// The scene may still send moves to the item when the drag is over (the event loop turns while the release is handled):
	// they would move the pictures of the clips with the press of the drag, when the clips have been moved already.
	if ( !dragging )
		return;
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
	// the other buttons do not end the drag
	if ( event->button() != Qt::LeftButton )
		return;
	
	// before anything which lets the events through
	bool wasDragging = dragging;
	dragging = false;
	if ( !wasDragging || firstMove )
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
