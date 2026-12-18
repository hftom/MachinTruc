#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QTextStream>
#include <QMimeData>
#include <QInputDialog>
#include <QMessageBox>
#include <QScrollBar>

#include "undoclipadd.h"
#include "undoclipremove.h"
#include "undoclipmove.h"
#include "undoeffectparams.h"
#include "undoclipresize.h"
#include "undoclipspeed.h"
#include "undoclipsplit.h"
#include "undoripple.h"
#include "undoroll.h"
#include "undoplayhead.h"
#include "undoeffectadd.h"
#include "undoeffectremove.h"
#include "undotrackadd.h"
#include "undoeffectmove.h"
#include "undoeffectresize.h"
#include "undoeffectreorder.h"
#include "undoeffectbypass.h"
#include "undomute.h"
#include "undoeffectparam.h"
#include "undoeffectanim.h"
#include "undotransitionchanged.h"

#include "engine/filtercollection.h"
#include "gui/addtransitiondialog.h"
#include "gui/mimetypes.h"
#include "gui/presets.h"
#include "gui/topwindow.h"
#include "gui/addclipsdialog.h"
#include "timeline/timeline.h"

#define MINTRACKLENGTH 300
#define DEFAULTZOOM 25600.0
#define ZOOMMAX 3276800.0
#define ZOOMMIN 800.0



Timeline::Timeline( TopWindow *parent, QUndoStack *stack ) : QGraphicsScene(),
	zoom( DEFAULTZOOM ),
	currentZoom( DEFAULTZOOM ),
	viewWidth( 0 ),
	effectItem( NULL ),
	scene( NULL ),
	topParent( parent ),
	selectWindowItem( NULL ),
	forceEnsureVisible( false ),
	viewHeld( false ),
	anchored( false ),
	anchorTime( 0 ),
	anchorX( 0 ),
	slipping( NULL ),
	slipOrigin( 0 ),
	undoStack(stack),
	inconsistencyReported( false )
{
	checkTimer.setSingleShot( true );
	checkTimer.setInterval( 500 );
	connect( &checkTimer, &QTimer::timeout, this, &Timeline::checkViews );
	ovdTimer.setSingleShot( true );
	ovdTimer.setInterval( 200 );
	connect( &ovdTimer, &QTimer::timeout, this, &Timeline::commitOvdDrag );
	setBackgroundBrush( QBrush( QColor(20,20,20) ) );
	
	cursor = new CursorViewItem();
	addItem( cursor );
	cursor->setZValue( ZCURSOR );
	cursor->setPos( 0, 0 );
	
	ruler = new RulerViewItem();
	addItem( ruler );
	ruler->setZValue( ZRULER );
	ruler->setTimeScale( MICROSECOND / zoom );
	ruler->setPos( 0, 0 );
	
	zoomAnim = new QPropertyAnimation( this, "animZoom" );
	zoomAnim->setDuration( 250 );
	zoomAnim->setEasingCurve( QEasingCurve::InOutSine );
	
	mouseScenePosition = QPointF( -1, -1 );
}



Timeline::~Timeline()
{
}



void Timeline::viewMouseMove( QPointF pos )
{
	int t = qMax( 0, getTrack( pos ) );
	if ( pos.y() < RULERHEIGHT )
		t = tracks.count() - 1;

	mouseScenePosition = QPointF( pos.x(), t );

	if (timelineScroller.running) {		
		QGraphicsView *v = views().first();
		QPoint delta = v->mapFromScene(pos.x() - timelineScroller.moveStartPosition, 0);
		delta = v->mapToScene(delta).toPoint();
		
		qDebug() << "delta=" << delta;

		QScrollBar *hbar = v->horizontalScrollBar();
		hbar->setValue(hbar->value() - delta.x());
		timelineScroller.moveStartPosition = pos.x();
	}
}



void Timeline::viewMouseLeave()
{
	mouseScenePosition = QPointF( -1, -1 );
}



void Timeline::viewScrolled( qreal top )
{
	ruler->setY( qMax( 0.0, top ) );
	cursor->setHandleTop( ruler->y() );
}



void Timeline::chooseTrack( QPointF p )
{
	// not on the ruler, which can be over a track
	if ( p.y() < ruler->y() + RULERHEIGHT )
		return;
	int track = getTrack( p );
	if ( track >= 0 )
		cursor->setActiveTrack( track );
}



void Timeline::startMoveTimeline()
{
	timelineScroller.running = true;
	timelineScroller.moveStartPosition = mouseScenePosition.x();
	timelineScroller.scrollBarStartPosition = views().first()->horizontalScrollBar()->value();
	qDebug() << "moveTimelineStartPosition" << timelineScroller.moveStartPosition;
}



void Timeline::viewSizeChanged( const QSize &size )
{
	viewWidth = size.width();
	updateAfterEdit( false, true );
}



void Timeline::setTrackHeight( int height )
{
	height = qBound( TRACKHEIGHTMIN, height, TRACKHEIGHTMAX );
	if ( height == trackHeight() )
		return;
	trackHeight() = height;

	for ( int i = 0; i < tracks.count(); ++i ) {
		TrackViewItem *track = tracks.at( tracks.count() - 1 - i );
		QRectF r = track->rect();
		r.setHeight( height );
		track->setRect( r );
		track->setPos( 0, ((height + 1) * i) + RULERHEIGHT );
	}
	// clips, transitions and effects
	foreach ( QGraphicsItem *it, items() ) {
		int type = it->data( DATAITEMTYPE ).toInt();
		// not the ruler nor the playhead, which are other kinds of items
		if ( type == TYPECLIP || type == TYPETRANSITION || type == TYPEFILTER )
			((AbstractViewItem*)it)->updateHeight();
	}
	cursor->setHeight( (tracks.count() * (height + 1)) + RULERHEIGHT );
	cursor->setActiveTrack( cursor->getActiveTrack() );
	updateAfterEdit(false, true);
	update();
}



void Timeline::wheelEvent( QGraphicsSceneWheelEvent *e )
{
	if ( (e->modifiers() & Qt::ControlModifier) && (e->modifiers() & Qt::ShiftModifier) ) {
		setTrackHeight( trackHeight() + (e->delta() > 0 ? 6 : -6) );
		e->accept();
	}
	else if ( e->modifiers() & Qt::ControlModifier ) {
		// what is under the mouse stays there
		double left = views().isEmpty() ? 0 : views().first()->mapToScene( 0, 0 ).x();
		zoomAt( e->delta() > 0, e->scenePos().x() * currentZoom, e->scenePos().x() - left );
		e->accept();
	}
}



void Timeline::zoomInOut( bool in )
{
	anchored = false;
	startZoom( in );
}



void Timeline::zoomAt( bool in, double time, double viewX )
{
	anchored = true;
	anchorTime = time;
	anchorX = viewX;
	startZoom( in );
}



void Timeline::startZoom( bool in )
{
	double oldzoom = zoom;

	if ( in ) {
		if ( zoom > ZOOMMIN )
			zoom /= 2.0;
	}
	else {
		if ( zoom < ZOOMMAX )
			zoom *= 2;
	}

	if ( oldzoom != zoom ) {
		zoomAnim->stop();
		zoomAnim->setKeyValueAt( 0, getCurrentZoom() );
		zoomAnim->setKeyValueAt( 1, zoom );
		zoomAnim->start();
	}
}



void Timeline::setZoomShowing( double duration, int pixels )
{
	if ( pixels <= 0 )
		return;
	// the scales double from one to the next
	double target = qMax( duration, 0.0 ) / pixels;
	double z = zoom;
	while ( z < ZOOMMAX && z * M_SQRT2 < target )
		z *= 2;
	while ( z > ZOOMMIN && z / M_SQRT2 > target )
		z /= 2.0;
	if ( z == zoom && z == currentZoom )
		return;
	zoomAnim->stop();
	zoom = z;
	anchored = false;
	setCurrentZoom( z );
}



void Timeline::setCurrentZoom( qreal z )
{
	int i, j;
	for ( i = 0; i < tracks.count(); ++i ) {
		TrackViewItem *tv = tracks.at( i );
		QList<QGraphicsItem*> list = tv->childItems();
		for ( j = 0; j < list.count(); ++j ) {
			AbstractViewItem *it = (AbstractViewItem*)list.at( j );
			it->setScale( z );
		}
	}
	ruler->setTimeScale( MICROSECOND / z );
	cursor->setX( (cursor->x() * currentZoom) / z );
	updateLength();
	if ( anchored && !views().isEmpty() )
		views().first()->horizontalScrollBar()->setValue( qRound( anchorTime / z - anchorX ) );
	else
		emit centerOn( cursor );
	currentZoom = z;
	updateZone();
	update();
}



qreal Timeline::getCurrentZoom()
{
	return currentZoom;
}



void Timeline::selectAll()
{
	int n = 0, total = 0;

	for ( int j = 0; j < tracks.count(); ++j ) {
		QList<QGraphicsItem*> list = tracks.at( j )->childItems();
		for ( int i = 0; i < list.count(); ++i ) {
			QGraphicsItem *it = list.at( i );
			if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
				++total;
			}
		}
	}
	for ( int j = 0; j < tracks.count(); ++j ) {
		QList<QGraphicsItem*> list = tracks.at( j )->childItems();
		for ( int i = 0; i < list.count(); ++i ) {
			QGraphicsItem *it = list.at( i );
			if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
				itemSelected((ClipViewItem*)it, n > 0, n < total - 1);
				++n;
			}
		}
	}
}



void Timeline::itemSelected( AbstractViewItem *it, bool extend, bool moreToCome )
{
	if ( effectItem ) {
		removeItem( effectItem );
		delete effectItem;
		effectItem = NULL;
	}

	if (!it || !extend) {
		while (selectedItems.count()) {
			selectedItems.takeFirst()->setSelected( 0 );
		}
	}
	if ( it ) {
		int pos = selectedItems.indexOf(it);
		if (pos == -1) {
			if (!selectedItems.count() || !extend) {
				it->setSelected( 2 );
			}
			else {
				it->setSelected( 1 );
			}
			selectedItems.append(it);
		}
		else {
			it->setSelected( 0 );
			selectedItems.takeAt( pos );
			if ( selectedItems.count() ) {
				selectedItems.first()->setSelected( 2 );
			}
		}
	}
	
	if (!moreToCome) {
		emit clipSelected( selectedItems.count() 
			? selectedItems.first()->data( DATAITEMTYPE ).toInt() == TYPECLIP ? (ClipViewItem*)selectedItems.first() : NULL
			: NULL
		);
	}
}



ClipViewItem* Timeline::getSelectedClip()
{
	ClipViewItem *it = NULL;
	if ( selectedItems.count() ) {
		if ( selectedItems.first()->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			it = (ClipViewItem*)selectedItems.first();
		}
	}
	
	return it;
}



void Timeline::trackPressed( QPointF p )
{
	double pts = p.x() * currentZoom;
	qint64 i = pts / scene->getProfile().getVideoFrameDuration();
	pts = i;
	emit seekTo( pts * scene->getProfile().getVideoFrameDuration() );
}



void Timeline::trackSelectWindow( QPointF p )
{
	if ( selectWindowItem ) {
		removeItem( selectWindowItem );
		delete selectWindowItem;
		selectWindowItem = NULL;
	}
	
	selectWindowItem = new SelectWindowItem( p );
	addItem( selectWindowItem );
}



void Timeline::trackSelectWindowMove( QPointF p )
{
	if (selectWindowItem) {
		selectWindowItem->setEndPoint( p );
	}
}



void Timeline::trackSelectWindowRelease(bool extend)
{
	timelineScroller.running = false;

	if ( !selectWindowItem ) {
		return;
	}
	
	QList<QGraphicsItem *> list = selectWindowItem->collidingItems();
	int n = 0;
	for (int i = 0; i < list.count(); ++i) {
		QGraphicsItem *it = list.at(i);
		if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			++n;
		}
	}
	if (!extend) {
		itemSelected(NULL);
	}
	for (int i = 0; i < list.count(); ++i) {
		QGraphicsItem *it = list.at(i);
		if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			itemSelected( (ClipViewItem*)it, extend || i > 0, i < n - 1 );
		}
	}
	
	removeItem( selectWindowItem );
	delete selectWindowItem;
	selectWindowItem = NULL;
}



void Timeline::playheadMoved( double p )
{
	double pts = p * currentZoom;
	double d = scene->getProfile().getVideoFrameDuration();
	qint64 i = pts / d;
	pts = i;
	pts *= d;
	double seek = pts;

	i = ( pts + ( d / 2.0 ) ) / d;
	pts = i * d;
	// before the seek, which lets the events in: a later move may come meanwhile,
	// and its position must not be overridden by this one
	cursor->setX( qBound(0.0, pts / currentZoom, scene->getDuration() / currentZoom) );
	emit seekTo( seek );
	emit overviewChanged();
}



void Timeline::setCursorPos( double pts, bool isPlaying )
{
	double d = scene->getProfile().getVideoFrameDuration();
	qint64 i = ( pts + ( d / 2.0 ) ) / d;
	pts = i * d;
	if (!cursor->cursorIsMoving()) {
		cursor->setX( pts / currentZoom );
	}
	emit overviewChanged();
	if ((isPlaying || forceEnsureVisible) && !viewHeld) {
		emit ensureVisible( cursor );
		forceEnsureVisible = false;
	}
}




void Timeline::nextEdge()
{
	double pts = cursor->x() * currentZoom;
	double spts = scene->nextEdge(pts);
	
	if (effectItem) {
		QSharedPointer<Filter> f;
		if ( effectItem->isVideoEffect() )
			f = effectItem->getClip()->videoFilters.at( effectItem->getIndex() );
		else
			f = effectItem->getClip()->audioFilters.at(  effectItem->getIndex() );
		
		double margin = scene->getProfile().getVideoFrameDuration() / 4.0;
		double edge = f->getPosition() + f->getPositionOffset() - margin;
		
		if (edge > pts && edge < spts) {
			spts = edge + margin;
		}
		else {
			edge += f->getLength();
			if (edge > pts && edge < spts) {
				spts = edge + margin;
			}
		}
	}
	
	forceEnsureVisible = true;
	emit seekTo( spts );
}



void Timeline::previousEdge()
{
	double pts = cursor->x() * currentZoom;
	double spts = scene->previousEdge(pts);
	
	if (effectItem) {
		QSharedPointer<Filter> f;
		if ( effectItem->isVideoEffect() )
			f = effectItem->getClip()->videoFilters.at( effectItem->getIndex() );
		else
			f = effectItem->getClip()->audioFilters.at(  effectItem->getIndex() );
		
		double margin = scene->getProfile().getVideoFrameDuration() / 4.0;
		double edge = f->getPosition() + f->getPositionOffset() + f->getLength() + margin;
		
		if (edge < pts && edge > spts) {
			spts = edge;
		}
		else {
			edge -= f->getLength();
			if (edge < pts && edge > spts) {
				spts = edge;
			}
		}
	}
	
	forceEnsureVisible = true;
	emit seekTo( spts );
}


#define ADDABOVE 100
#define ADDBELOW 101
#define RMTRACK 102
#define MUTETRACKSOUND 103
#define MUTETRACKPICTURE 104
void Timeline::trackPressedRightBtn( TrackViewItem *t, QPoint p )
{
	QMenu menu;
	QAction *action = menu.addAction( tr("Add track above") );
	action->setData( ADDABOVE );
	action = menu.addAction( tr("Add track below") );
	action->setData( ADDBELOW );
	action = menu.addAction( tr("Delete track") );
	action->setData( RMTRACK );
	menu.addSeparator();
	int index = tracks.indexOf( t );
	bool soundOff = index >= 0 && trackMuted( index, false ), pictureOff = index >= 0 && trackMuted( index, true );
	action = menu.addAction( soundOff ? tr("Unmute sound of the track") : tr("Mute sound of the track") );
	action->setData( MUTETRACKSOUND );
	action = menu.addAction( pictureOff ? tr("Unmute picture of the track") : tr("Mute picture of the track") );
	action->setData( MUTETRACKPICTURE );
	action = menu.exec( p );
	
	if ( !action )
		return;
	
	for ( int i = 0; i < tracks.count(); ++i ) {
		if ( tracks[i] == t ) {
			int what = action->data().toInt();
			switch ( what ) {
				case MUTETRACKSOUND: muteTrack( i, false, !soundOff ); break;
				case MUTETRACKPICTURE: muteTrack( i, true, !pictureOff ); break;
				case ADDABOVE: emit trackRequest( false, i + 1 ); break;
				case ADDBELOW: emit trackRequest( false, i ); break;
				case RMTRACK: {
					if ( tracks.count() < 2 )
						return;
					emit trackRequest( true, i ); break;
				}
			}
			break;
		}
	}
}



void Timeline::trackRemoved( int index )
{
	UndoTrackAdd *u = new UndoTrackAdd(this, index, true);
	undoStack->push(u);
}



void Timeline::trackAdded( int index )
{
	addTrack( index );
}



void Timeline::addTrack( int index, bool noUndo )
{
	if (noUndo) {
		// we are called from setScene to add a track view for the already existing track model
		// so we call the above with true as last param to not create the track model again 
		commandTrackAddRemove(index, false, true);
	}
	else {
		UndoTrackAdd *u = new UndoTrackAdd(this, index, false);
		undoStack->push(u);
	}
}



void Timeline::clipDoubleClicked()
{
	emit showEffects();
}



void Timeline::showEffect( bool isVideo, int index )
{
	if ( effectItem ) {
		removeItem( effectItem );
		delete effectItem;
		effectItem = NULL;
	}
	if ( index == -1 )
		return;
	
	ClipViewItem *cv = (ClipViewItem*)selectedItems.first();
	QSharedPointer<Filter> f;
	if ( isVideo )
		f = cv->getClip()->videoFilters.at( index );
	else
		f = cv->getClip()->audioFilters.at( index );
	effectItem = new ClipEffectViewItem( cv->getClip(), f->getFilterName(), isVideo, index, currentZoom );
	effectItem->setParentItem( tracks.at( getTrack( cv->sceneBoundingRect().topLeft() ) ) );
}



void Timeline::transitionSelected( TransitionViewItem *it )
{
	QList<QGraphicsItem*> list = items( it->mapToScene( it->rect().topLeft() ), Qt::IntersectsItemBoundingRect, Qt::AscendingOrder );
	for ( int i = 0; i < list.count(); ++i ) {
		QGraphicsItem *item = list.at( i );
		if ( item->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			ClipViewItem *cv = (ClipViewItem*)item;
			if ( cv->getTransition() == it )  {
				itemSelected( cv );
				emit showTransition();
				break;
			}
		}
	}
}



void Timeline::dropTransition( TransitionViewItem *it, QString identifier, bool isVideo )
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QList<FilterEntry> &list = isVideo ? fc->videoTransitions : fc->audioTransitions;
	QString name;
	for ( int i = 0; i < list.count(); ++i ) {
		if ( list[i].identifier == identifier )
			name = list[i].name;
	}
	if ( name.isEmpty() )
		return;
	QList<QGraphicsItem*> items = this->items( it->mapToScene( it->rect().topLeft() ), Qt::IntersectsItemBoundingRect, Qt::AscendingOrder );
	foreach ( QGraphicsItem *item, items ) {
		if ( item->data( DATAITEMTYPE ).toInt() != TYPECLIP )
			continue;
		ClipViewItem *cv = (ClipViewItem*)item;
		if ( cv->getTransition() != it || !cv->getClip()->getTransition() )
			continue;
		QSharedPointer<GLFilter> vf = cv->getClip()->getTransition()->getVideoFilter();
		QSharedPointer<AudioFilter> af = cv->getClip()->getTransition()->getAudioFilter();
		QSharedPointer<Filter> now = isVideo ? vf.staticCast<Filter>() : af.staticCast<Filter>();
		if ( !now.isNull() && now->getIdentifier() == identifier ) {
			topParent->showInfo( tr("The transition is already as asked.") );
			return;
		}
		transitionChanged( cv->getClip(), name, isVideo );
		return;
	}
}



void Timeline::clipRightClick( ClipViewItem *cv )
{
	if ( !selectedItems.contains( cv ) )
		itemSelected( cv );

	QMenu menu;
	QAction *speedAction = menu.addAction( tr("Clip speed") );
	Cut before, after;
	bool hasBefore = cutBefore( cv, before ), hasAfter = cutAfter( cv, after );
	// several clips selected which follow each other: all their cuts at once
	QList<Cut> joined;
	if ( selectedClips().count() >= 2 )
		joined = cutsToJoin();
	QAction *transitionSelected = NULL;
	if ( joined.count() > 1 )
		transitionSelected = menu.addAction( tr("Transitions between the selected clips...") );
	QAction *transitionStart = menu.addAction( tr("Transition with the previous clip...") );
	transitionStart->setEnabled( hasBefore );
	QAction *transitionEnd = menu.addAction( tr("Transition with the next clip...") );
	transitionEnd->setEnabled( hasAfter );
	// the files of a timeline would go by at their own speed: it is shown as it is
	speedAction->setEnabled( cv->getClip()->getType() != InputBase::TIMELINE );
	menu.addSeparator();
	// all the selected clips: cut unless they all are cut already
	QList<Clip*> chosen = selectedClips();
	bool soundCut = true, pictureCut = true;
	foreach ( Clip *chosenClip, chosen ) {
		soundCut = soundCut && chosenClip->audioMuted();
		pictureCut = pictureCut && chosenClip->videoMuted();
	}
	QAction *muteSound = menu.addAction( soundCut ? tr("Unmute sound") : tr("Mute sound") );
	QAction *mutePicture = menu.addAction( pictureCut ? tr("Unmute picture") : tr("Mute picture") );
	menu.addSeparator();
	// the effects of the picture of the clip, to be used again
	QAction *savePreset = menu.addAction( tr("Save as a compound effect...") );
	savePreset->setEnabled( cv->getClip()->videoFilters.count() > 0 );
	menu.addSeparator();
	QAction *del = menu.addAction( tr("Delete") + "\t" + tr("Del") );
	menu.addAction( tr("Delete and close the gap") + "\t" + tr("Shift+Del") );
	QAction *rippleAll = menu.addAction( tr("Delete and close the gap on all tracks") + "\t" + tr("Ctrl+Shift+Del") );
	QAction *action = menu.exec( QCursor::pos() );
	if ( !action )
		return;
	if ( action == savePreset ) {
		Clip *clip = cv->getClip();
		// later: the clip is still handling the click
		QTimer::singleShot( 0, this, [this, clip](){ emit presetRequested( clip ); } );
		return;
	}
	if ( action == muteSound || action == mutePicture ) {
		// later: the clip is still handling the click
		bool video = action == mutePicture;
		bool mute = !(video ? pictureCut : soundCut);
		QTimer::singleShot( 0, this, [this, chosen, video, mute](){ muteClips( chosen, video, mute ); } );
		return;
	}
	if ( transitionSelected && action == transitionSelected ) {
		// later: the clip is still handling the click
		QTimer::singleShot( 0, this, [this, joined](){ addTransitionAt( joined ); } );
		return;
	}
	if ( action == transitionStart || action == transitionEnd ) {
		QList<Cut> cuts;
		cuts << ( action == transitionStart ? before : after );
		// later: the clip is still handling the click
		QTimer::singleShot( 0, this, [this, cuts](){ addTransitionAt( cuts ); } );
		return;
	}
	if ( action != speedAction ) {
		// later: the clip is still handling the click
		QMetaObject::invokeMethod( this, "deleteClips", Qt::QueuedConnection,
			Q_ARG( bool, action != del ), Q_ARG( bool, action == rippleAll ) );
		return;
	}

	Clip *c = cv->getClip();
	double oldSpeed = c->getSpeed();
	double oldLength = c->length();
	double speed = QInputDialog::getDouble( topParent, tr("Clip speed"), tr("Set a negative value to reverse."), oldSpeed, -10.0, 10.0, 2 );
	if ( speed == 0 )
		speed = 0.01;
	if ( speed != oldSpeed ) {
		double newLength = (1.0 / qAbs(speed)) * c->length() / (1.0 / qAbs(oldSpeed));
		int track = getTrack( cv->sceneBoundingRect().topLeft() );
		// set new speed now, since scene->canResize needs it
		// and restore oldSpeed if we can't resize
		// We set a positive speed so that scene->canResize
		// does not change clip->start
		c->setSpeed( qAbs(speed) );
		Transition *tail = scene->getTailTransition(c, track);
		Transition *oldTail = tail ? new Transition(tail) : NULL;
		if ( scene->canResize( c, newLength, track ) ) {
			updateTransitions( cv, true );
			cv->setLength( newLength );
			updateTransitions( cv, false );
			scene->resize( c, newLength, track );
			// set the real speed now
			c->setSpeed( speed );
			clipThumbRequest( cv, true );
			clipThumbRequest( cv, false );
			// force scene update
			scene->changed();
			UndoClipSpeed *u = new UndoClipSpeed(this, c, track, oldSpeed, speed, oldLength, c->length(), oldTail, scene->getTailTransition(c, track), true);
			undoStack->push(u);
			// the command has its own copy
			delete oldTail;
			QTimer::singleShot ( 1, this, SIGNAL(updateFrame()) );
			QTimer::singleShot ( 1, this, SLOT(updateLength()) );
		}
		else {
			delete oldTail;
			QMessageBox::warning( topParent, tr("Warning"), tr("There is not enougth room to resize this clip. Move next clips and try again.") );
			c->setSpeed( oldSpeed );
		}
	}
}



// the waveforms follow the audio effect while it is dragged
void Timeline::previewEffect()
{
	if ( !effectItem || effectItem->isVideoEffect() )
		return;
	ClipViewItem::draggedFilter = effectItem->getClip()->audioFilters.at( effectItem->getIndex() ).data();
	ClipViewItem::draggedStart = effectItem->getPosition();
	ClipViewItem::draggedLength = effectItem->getLength();
	update();
}



void Timeline::effectCanMove( QPointF mouse, double clipStartPos, QPointF clipStartMouse, bool unsnap )
{
	double newPos = ( mouse.x() * currentZoom ) - ( (clipStartMouse.x() * currentZoom) - clipStartPos );
		
	if ( !unsnap )
		snapMove( effectItem, newPos, mouse.x(), ( clipStartMouse.x() - (clipStartPos / currentZoom) ), false );

	if ( scene->effectCanMove( effectItem->getClip(), newPos, effectItem->isVideoEffect(), effectItem->getIndex() ) ) {
		effectItem->setPosition( newPos );
		previewEffect();
	}
}



void Timeline::effectMoved( QPointF clipMouseStart )
{
	Q_UNUSED(clipMouseStart);
	ClipViewItem::draggedFilter = NULL;
	QSharedPointer<Filter> f;
	if ( effectItem->isVideoEffect() )
		f = effectItem->getClip()->videoFilters.at( effectItem->getIndex() );
	else
		f = effectItem->getClip()->audioFilters.at( effectItem->getIndex() );

	double oldPosOffset = f->getPositionOffset();
	scene->effectMove( effectItem->getClip(), effectItem->getPosition(), effectItem->isVideoEffect(), effectItem->getIndex() );
	
	if (oldPosOffset != f->getPositionOffset()) {
		UndoEffectMove *u = new UndoEffectMove(this, effectItem->getClip(), f->getPosition() + oldPosOffset,
											   f->getPosition() + f->getPositionOffset(), effectItem->isVideoEffect(), effectItem->getIndex(), true);
		undoStack->push(u);
	}

	updateAfterEdit(true, false);
}



void Timeline::effectCanResize( int way, QPointF mouse, double clipStartPos, double clipStartLen, QPointF clipStartMouse, bool unsnap )
{
	if ( way == 2 ) {
		double newLength = clipStartLen + ( mouse.x() * currentZoom ) - ( clipStartMouse.x() * currentZoom);
		if ( !unsnap )
			snapResize( effectItem, way, newLength, mouse.x(), ( clipStartMouse.x() - ((effectItem->getPosition() + clipStartLen) / currentZoom) ) );
		if ( scene->effectCanResize( effectItem->getClip(), newLength, effectItem->isVideoEffect(), effectItem->getIndex() ) ) {
			effectItem->setLength( newLength );
			previewEffect();
		}
	}
	else {
		double newPos = ( mouse.x() * currentZoom ) - ( (clipStartMouse.x() * currentZoom) - clipStartPos );
		if ( !unsnap )
			snapResize( effectItem, way, newPos, mouse.x(), ( clipStartMouse.x() - ( clipStartPos / currentZoom ) ) );
		if ( newPos < 0 )
			newPos = 0;
		double endPos = clipStartPos + clipStartLen;
		if ( scene->effectCanResizeStart( effectItem->getClip(), newPos, endPos, effectItem->isVideoEffect(), effectItem->getIndex() ) ) {
			effectItem->setGeometry( newPos, endPos - newPos );
			previewEffect();
		}
	}
}



void Timeline::effectResized( int way )
{
	ClipViewItem::draggedFilter = NULL;
	QSharedPointer<Filter> f;
	if ( effectItem->isVideoEffect() )
		f = effectItem->getClip()->videoFilters.at( effectItem->getIndex() );
	else
		f = effectItem->getClip()->audioFilters.at( effectItem->getIndex() );

	double oldLen = f->getLength();
	double oldOffset = f->getPositionOffset();

	if ( way == 2 )
		scene->effectResize( effectItem->getClip(), effectItem->getLength(), effectItem->isVideoEffect(), effectItem->getIndex() );
	else
		scene->effectResizeStart( effectItem->getClip(), effectItem->getPosition(), effectItem->getLength(), effectItem->isVideoEffect(), effectItem->getIndex() );
	
	UndoEffectResize *u = new UndoEffectResize(this, effectItem->getClip(), way != 2, oldOffset, f->getPositionOffset(), f->getPosition(),
											   oldLen, f->getLength(), effectItem->isVideoEffect(), effectItem->getIndex(), true);
	undoStack->push(u);

	updateAfterEdit(true, false);
}



void Timeline::updateTransitions( ClipViewItem *clip, bool remove )
{
	// begin
	ClipViewItem *begin = NULL;
	QList<QGraphicsItem*> list = items( clip->mapToScene( clip->rect().topLeft() ), Qt::IntersectsItemBoundingRect, Qt::AscendingOrder );
	for ( int i = 0; i < list.count(); ++i ) {
		QGraphicsItem *it = list.at( i );
		if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			ClipViewItem *cv = (ClipViewItem*)it;
			if ( cv != clip ) {
				clip->updateTransition( remove ? 0 : cv->getPosition() + cv->getLength() - clip->getPosition() );
				begin = cv;
				break;
			}
		}
	}
	// end
	QPointF p = clip->mapToScene( clip->rect().topRight() );
	p.rx() -= scene->getProfile().getVideoFrameDuration() / 2.0 / currentZoom;
	list = items( p, Qt::IntersectsItemBoundingRect, Qt::AscendingOrder );
	for ( int i = 0; i < list.count(); ++i ) {
		QGraphicsItem *it = list.at( i );
		if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			ClipViewItem *cv = (ClipViewItem*)it;
			if ( cv != clip && cv != begin ) {
				cv->updateTransition( remove ? 0 : clip->getPosition() + clip->getLength() - cv->getPosition() );
				break;
			}
		}
	}
}



void Timeline::collectMovingItems( double from )
{
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;
	movingItems.clear();
	for ( int t = 0; t < tracks.count(); ++t ) {
		QList<QGraphicsItem*> list = tracks.at( t )->childItems();
		for ( int i = 0; i < list.count(); ++i ) {
			if ( list.at( i )->data( DATAITEMTYPE ).toInt() != TYPECLIP )
				continue;
			AbstractViewItem *av = (AbstractViewItem*)list.at( i );
			if ( av->getPosition() > from - margin )
				movingItems.append( av );
		}
	}
}



void Timeline::placeClipView( ClipViewItem *cv, double position )
{
	cv->setPosition( position );
	// a transition starts where its clip does
	if ( cv->getTransition() )
		cv->getTransition()->setPosition( position );
}



void Timeline::updateMovingTransitions( bool remove )
{
	for ( int t = 0; t < tracks.count(); ++t ) {
		ClipViewItem *first = NULL;
		foreach ( AbstractViewItem *av, movingItems ) {
			if ( av->parentItem() == tracks.at( t ) && av->data( DATAITEMTYPE ).toInt() == TYPECLIP
				&& (!first || av->getPosition() < first->getPosition()) )
				first = (ClipViewItem*)av;
		}
		if ( first )
			updateTransitions( first, remove );
	}
}



void Timeline::clipItemCanMove( ClipViewItem *clip, QPointF mouse, double clipStartPos, QPointF clipStartMouse, bool unsnap, bool multiMove, bool allTracks )
{
	// chosen once, as the items already moved may pass others which stay
	if ( allTracks && movingItems.isEmpty() ) {
		collectMovingItems( clip->getPosition() );
		noteEdit( QString( "move of all tracks starts: %1 clips from %2, track %3" ).arg( movingItems.count() ).arg( clip->getPosition() )
			.arg( getTrack( clip->sceneBoundingRect().topLeft() ) ) );
	}

	double newPos = ( mouse.x() * currentZoom ) - ( (clipStartMouse.x() * currentZoom) - clipStartPos );
		
	if ( !unsnap )
		snapMove( clip, newPos, mouse.x(), ( clipStartMouse.x() - (clipStartPos / currentZoom) ), multiMove );
		
	int itemTrack = getTrack( clip->sceneBoundingRect().topLeft() );
	if ( newPos < 0 )
		newPos = 0;
	int newTrack = getTrack( mouse );
	if ( newTrack < 0 )
		newTrack = itemTrack;
	if ( allTracks ) {
		if ( scene->canMoveAllTracks( clip->getClip(), itemTrack, newPos ) ) {
			double delta = newPos - clip->getPosition();
			updateMovingTransitions( true );
			foreach ( AbstractViewItem *av, movingItems )
				placeClipView( (ClipViewItem*)av, av->getPosition() + delta );
			updateMovingTransitions( false );
		}
	}
	else if ( multiMove ) {
		bool allowed = scene->canMoveMulti( clip->getClip(), clip->getClip()->length(), newPos, itemTrack );
		// the last event of the drag, for the report of a check which fails
		lastMoveEvent = QString( "%1 buttons %2 newPos %3 shown %4 allowed %5" ).arg( QTime::currentTime().toString( "hh:mm:ss.zzz" ) )
			.arg( (int)QGuiApplication::mouseButtons() ).arg( newPos ).arg( clip->getPosition() ).arg( allowed );
		if ( QGuiApplication::mouseButtons() == Qt::NoButton )
			noteEdit( "move event without a mouse button: " + lastMoveEvent );
		if ( allowed ) {
			double start = clip->getPosition();
			double delta = newPos - start;
			updateTransitions( clip, true );
			QList<QGraphicsItem*> list = tracks.at( itemTrack )->childItems();
			for ( int i = 0; i < list.count(); ++i ) {
				QGraphicsItem *it = list.at( i );
				if ( it->data( DATAITEMTYPE ).toInt() >= TYPECLIP ) {
					AbstractViewItem *av = (AbstractViewItem*)it;
					if ( av->getPosition() < start )
						continue;
					av->moveDelta( delta );
				}
			}
			updateTransitions( clip, false );
		}
	}
	else {
		if ( scene->canMove( clip->getClip(), clip->getClip()->length(), newPos, newTrack ) ) {
			updateTransitions( clip, true );
			clip->setParentItem( tracks.at( newTrack ) );
			clip->setPosition( newPos );
			updateTransitions( clip, false );
		}
	}
}



void Timeline::clipItemMoved( ClipViewItem *clip, QPointF clipStartMouse, bool multiMove, bool allTracks )
{
	if ( allTracks ) {
		movingItems.clear();
		Clip *dragged = clip->getClip();
		double delta = clip->getPosition() - dragged->position();
		noteEdit( QString( "move of all tracks released: from %1 to %2" ).arg( dragged->position() ).arg( clip->getPosition() ) );
		if ( qAbs( delta ) < scene->getProfile().getVideoFrameDuration() / 4.0 )
			return;
		// the same move as the one of a track, on each of them, undone at once
		QList<Clip*> firsts = scene->firstClipsFrom( dragged->position() );
		undoStack->beginMacro( tr("Move all tracks") );
		for ( int t = 0; t < firsts.count(); ++t ) {
			Clip *c = firsts.at( t );
			if ( !c )
				continue;
			double oldPos = c->position();
			Transition *oldTrans = c->getTransition() ? new Transition(c->getTransition()) : NULL;
			scene->moveMulti( c, t, oldPos + delta );
			undoStack->push( new UndoClipMove(this, c, true, t, t, oldPos, c->position(), oldTrans, c->getTransition(), NULL, NULL, true) );
			delete oldTrans;
		}
		undoStack->endMacro();
		updateAfterEdit(true, true);
		return;
	}

	int newTrack = getTrack( clip->sceneBoundingRect().topLeft() );
	int oldTrack = multiMove ? newTrack : getTrack( clipStartMouse );
	Clip *c = clip->getClip();
	double oldPos = c->position();
	noteEdit( QString( "move released: multi %1, track %2 to %3, from %4 to %5" ).arg( multiMove ).arg( oldTrack ).arg( newTrack )
		.arg( oldPos ).arg( clip->getPosition() ) );
	Transition *oldTrans = c->getTransition() ? new Transition(c->getTransition()) : NULL;
	Transition *tail = multiMove ? NULL : scene->getTailTransition(c, oldTrack);
	Transition *oldTail = tail ? new Transition(tail) : NULL;
	if ( multiMove ) {
		scene->moveMulti( clip->getClip(), getTrack( clip->sceneBoundingRect().topLeft() ), clip->getPosition() );
	}
	else {
		scene->move( c, oldTrack, clip->getPosition(), newTrack );
	}
	
	// the track can change alone
	if (oldPos == c->position() && oldTrack == newTrack) {
		if (oldTrans) delete oldTrans;
		if (oldTail) delete oldTail;
		return;
	}
	
	UndoClipMove *u = new UndoClipMove(this, c, multiMove, oldTrack, newTrack, oldPos, c->position(), oldTrans, c->getTransition(),
									   oldTail, multiMove ? NULL : scene->getTailTransition(c, newTrack), true);
	undoStack->push(u);
	if (oldTrans) delete oldTrans;
	if (oldTail) delete oldTail;
	
	updateAfterEdit(true, true);
}



void Timeline::clipItemCanResize( ClipViewItem *clip, int way, QPointF mouse, double clipStartPos, double clipStartLen, QPointF clipStartMouse, bool unsnap )
{
	int track = getTrack( clip->sceneBoundingRect().topLeft() );
	
	if ( way == 2 ) {
		double newLength = clipStartLen + ( mouse.x() * currentZoom ) - ( clipStartMouse.x() * currentZoom);
		if ( !unsnap )
			snapResize( clip, way, newLength, mouse.x(), ( clipStartMouse.x() - ((clip->getPosition() + clipStartLen) / currentZoom) ) );
		if ( scene->canResize( clip->getClip(), newLength, track ) ) {
			updateTransitions( clip, true );
			clip->setLength( newLength );
			updateTransitions( clip, false );
		}
	}
	else {
		double newPos = ( mouse.x() * currentZoom ) - ( (clipStartMouse.x() * currentZoom) - clipStartPos );
		if ( !unsnap )
			snapResize( clip, way, newPos, mouse.x(), ( clipStartMouse.x() - ( clipStartPos / currentZoom ) ) );
		if ( newPos < 0 )
			newPos = 0;
		double endPos = clipStartPos + clipStartLen;
		if ( scene->canResizeStart( clip->getClip(), newPos, endPos, track ) ) {
			updateTransitions( clip, true );
			clip->setGeometry( newPos, endPos - newPos );
			updateTransitions( clip, false );
		}
	}
}



void Timeline::clipItemResized( ClipViewItem *clip, int way )
{
	int track = getTrack( clip->sceneBoundingRect().topLeft() );
	Transition *oldTrans, *newTrans;
	Clip *c = clip->getClip();
	double oldPos = c->position();
	double oldLen = c->length();
	if ( way == 2 ) {
		Transition *trans = scene->getTailTransition(c, track);
		oldTrans = trans ? new Transition(trans) : NULL;
		scene->resize( c, clip->getLength(), track );
		newTrans = scene->getTailTransition(c, track);
	}
	else {
		Transition *trans = c->getTransition();
		oldTrans = trans ? new Transition(trans) : NULL;
		scene->resizeStart( c, clip->getPosition(), clip->getLength(), track );
		newTrans = c->getTransition();
	}
	
	if (oldLen == c->length()) {
		if (oldTrans) delete oldTrans;
		return;
	}
	
	clipThumbRequest( clip, way != 2 );
	UndoClipResize *u = new UndoClipResize(this, c,  way != 2, track, oldPos, c->position(), oldLen, c->length(), oldTrans, newTrans, true);
	undoStack->push(u);
	if (oldTrans) delete oldTrans;
	
	updateAfterEdit(true, true);
}



void Timeline::snapResize( AbstractViewItem *item, int way, double &poslen, double mouseX, double itemScenePos )
{
	QRectF src = item->mapRectToScene( item->rect() );
	double delta = fabs( itemScenePos - ( mouseX - ( way == 2 ? src.right() : src.left() ) ) );
	if ( delta > SNAPWIDTH )
		return;
	QList<QGraphicsItem*> snapItems = items( src.left() - SNAPWIDTH, 0, src.right() + SNAPWIDTH, cursor->rect().height(), Qt::IntersectsItemBoundingRect, Qt::AscendingOrder );
	int i;
	for ( i = 0; i < snapItems.count(); ++i ) {
		QGraphicsItem *it = snapItems.at( i );
		if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			ClipViewItem *cv = (ClipViewItem*)it;
			if ( cv != item && !movingItems.contains( cv ) ) {
				QRectF dst = cv->mapRectToScene( cv->rect() );
				if ( way == 2 ) {
					if ( (dst.left() > src.right() - SNAPWIDTH) && (dst.left() < src.right() + SNAPWIDTH) ) {
						poslen = cv->getPosition() - item->getPosition() + (scene->getProfile().getVideoFrameDuration() / 4.0);
						return;
					}
					else if ( (dst.right() > src.right() - SNAPWIDTH) && (dst.right() < src.right() + SNAPWIDTH) ) {
						poslen = cv->getPosition() + cv->getLength() - item->getPosition() + (scene->getProfile().getVideoFrameDuration() / 4.0);
						return;
					}				
				}
				else {
					if ( (dst.left() > src.left() - SNAPWIDTH) && (dst.left() < src.left() + SNAPWIDTH) ) {
						poslen = cv->getPosition() + (scene->getProfile().getVideoFrameDuration() / 4.0);
						return;
					}
					else if ( (dst.right() > src.left() - SNAPWIDTH) && (dst.right() < src.left() + SNAPWIDTH) ) {
						poslen = cv->getPosition() + cv->getLength() + (scene->getProfile().getVideoFrameDuration() / 4.0);
						return;
					}
				}
			}
		}
		else if ( it->data( DATAITEMTYPE ).toInt() == TYPECURSOR ) {
			QRectF dst( cursor->x(), 0, 0, 0 );
			if ( way == 2 ) {
				if ( (dst.left() > src.right() - SNAPWIDTH) && (dst.left() < src.right() + SNAPWIDTH) ) {
					poslen = (dst.left() * currentZoom) - item->getPosition() + (scene->getProfile().getVideoFrameDuration() / 4.0);
					return;
				}				
			}
			else {
				if ( (dst.left() > src.left() - SNAPWIDTH) && (dst.left() < src.left() + SNAPWIDTH) ) {
					poslen = (dst.left() * currentZoom) + (scene->getProfile().getVideoFrameDuration() / 4.0);
					return;
				}
			}
		}
	}
}



void Timeline::snapMove( AbstractViewItem *item, double &pos, double mouseX, double itemScenePos, bool limit )
{
	QRectF src = item->mapRectToScene( item->rect() );
	double delta = fabs( itemScenePos - ( mouseX - src.left() ) );
	if ( delta > SNAPWIDTH )
		return;
	QList<QGraphicsItem*> snapItems = items( src.left() - SNAPWIDTH, 0, src.right() + SNAPWIDTH, cursor->rect().height(), Qt::IntersectsItemBoundingRect, Qt::AscendingOrder );
	int i;
	double posLimit = item->getPosition() + item->getLength();
	for ( i = 0; i < snapItems.count(); ++i ) {
		QGraphicsItem *it = snapItems.at( i );
		if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			ClipViewItem *cv = (ClipViewItem*)it;
			// no snapping on what moves with the item
			if ( movingItems.contains( cv ) )
				continue;
			if ( limit && cv->getPosition() >= posLimit )
				continue;
			if ( cv != item ) {
				QRectF dst = cv->mapRectToScene( cv->rect() );
				if ( (dst.left() > src.left() - SNAPWIDTH) && (dst.left() < src.left() + SNAPWIDTH) ) {
					pos = cv->getPosition() + (scene->getProfile().getVideoFrameDuration() / 4.0);
					return;
				}
				else if ( (dst.right() > src.left() - SNAPWIDTH) && (dst.right() < src.left() + SNAPWIDTH) ) {
					pos = cv->getPosition() + cv->getLength() + (scene->getProfile().getVideoFrameDuration() / 4.0);
					return;
				}
				else if ( (dst.left() > src.right() - SNAPWIDTH) && (dst.left() < src.right() + SNAPWIDTH) ) {
					pos = cv->getPosition() - item->getLength() + (scene->getProfile().getVideoFrameDuration() / 4.0);
					return;
				}
				else if ( (dst.right() > src.right() - SNAPWIDTH) && (dst.right() < src.right() + SNAPWIDTH) ) {
					pos = cv->getPosition() + cv->getLength() - item->getLength() + (scene->getProfile().getVideoFrameDuration() / 4.0);
					return;
				}				
			}
		}
		else if ( it->data( DATAITEMTYPE ).toInt() == TYPECURSOR ) {
			QRectF dst( cursor->x(), 0, 0, 0 );
			if ( (dst.left() > src.left() - SNAPWIDTH) && (dst.left() < src.left() + SNAPWIDTH) ) {
				pos = (dst.left() * currentZoom) + (scene->getProfile().getVideoFrameDuration() / 4.0);
				return;
			}
			else if ( (dst.left() > src.right() - SNAPWIDTH) && (dst.left() < src.right() + SNAPWIDTH) ) {
				pos = (dst.left() * currentZoom) - item->getLength() + (scene->getProfile().getVideoFrameDuration() / 4.0);
				return;
			}
		}
	}
}



int Timeline::getTrack( const QPointF &p )
{
	for ( int i = 0; i < tracks.count(); ++i ) {
		if ( tracks.at( i )->sceneBoundingRect().contains( QPointF( 0, p.y() ) ) )
			return i;
	}
	
	return -1;
}



ClipViewItem* Timeline::getClipViewItem(Clip *clip, int track)
{
	// search in given track
	if (track >= 0) {
		QList<QGraphicsItem*> list = tracks.at( track )->childItems();
		for ( int i = 0; i < list.count(); ++i ) {
			QGraphicsItem *it = list.at( i );
			if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
				ClipViewItem *cv = (ClipViewItem*)it;
				if ( cv->getClip() == clip ) {
					return cv;
				}
			}
		}
	}
	// search in all tracks
	for ( int j = 0; j < tracks.count(); ++j ) {
		QList<QGraphicsItem*> list = tracks.at( j )->childItems();
		for ( int i = 0; i < list.count(); ++i ) {
			QGraphicsItem *it = list.at( i );
			if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
				ClipViewItem *cv = (ClipViewItem*)it;
				if ( cv->getClip() == clip ) {
					return cv;
				}
			}
		}
	}

	//QMessageBox::warning( topParent, tr("Warning"), QString("no clipviewitem found for clip %1 on track %2, position %3")
	//	.arg(clip->sourcePath()).arg(track).arg(clip->position()/MICROSECOND));
	return NULL;
}



void Timeline::updateAfterEdit(bool doFrame, bool doLength)
{
	noteEdit( undoStack && undoStack->index() > 0 ? undoStack->text( undoStack->index() - 1 ) : QString( "-" ) );
	checkTimer.start();
	if (doLength) {
		updateLength();
	}
	if (doFrame) {
		emit updateFrame();
	}
}



// the clips in tenths of seconds as shown and, after a slash when it is not the same, as they are
QString Timeline::snapshot()
{
	QString text;
	if ( !scene )
		return text;
	for ( int t = 0; t < scene->tracks.count() && t < tracks.count(); ++t ) {
		text += QString( " %1:" ).arg( t );
		for ( int i = 0; i < scene->tracks.at( t )->clipCount(); ++i ) {
			Clip *c = scene->tracks.at( t )->clipAt( i );
			ClipViewItem *item = getClipViewItem( c, t );
			QString shown = item ? QString::number( qRound( item->getPosition() / 100000 ) ) : QString( "?" );
			QString real = QString::number( qRound( c->position() / 100000 ) );
			text += shown == real ? shown : shown + "/" + real;
			text += ",";
		}
	}
	return text;
}



void Timeline::noteEdit( const QString &what )
{
	recentEdits.append( QString( "%1 zoom %2/%3 %4 |%5" ).arg( QTime::currentTime().toString( "hh:mm:ss.zzz" ) )
		.arg( zoom ).arg( currentZoom ).arg( what ).arg( snapshot() ) );
	while ( recentEdits.count() > 40 )
		recentEdits.removeFirst();
}



QStringList Timeline::viewMismatches()
{
	QStringList list;
	if ( !scene || scene->tracks.count() != tracks.count() ) {
		list << "tracks of the scene and of the timeline differ";
		return list;
	}
	const double tolerance = 1000;
	for ( int t = 0; t < tracks.count(); ++t ) {
		int views = 0;
		foreach ( QGraphicsItem *item, tracks.at( t )->childItems() )
			views += item->data( DATAITEMTYPE ).toInt() == TYPECLIP;
		if ( views != scene->tracks.at( t )->clipCount() )
			list << QString( "track %1: %2 clips shown for %3 clips" ).arg( t ).arg( views ).arg( scene->tracks.at( t )->clipCount() );
		for ( int i = 0; i < scene->tracks.at( t )->clipCount(); ++i ) {
			Clip *c = scene->tracks.at( t )->clipAt( i );
			ClipViewItem *item = getClipViewItem( c, t );
			if ( !item ) {
				list << QString( "track %1 clip %2: nothing shown" ).arg( t ).arg( i );
				continue;
			}
			if ( qAbs( item->getPosition() - c->position() ) > tolerance || qAbs( item->getLength() - c->length() ) > tolerance )
				list << QString( "track %1 clip %2: shown %3+%4, is %5+%6" ).arg( t ).arg( i )
					.arg( item->getPosition() ).arg( item->getLength() ).arg( c->position() ).arg( c->length() );
			else if ( qAbs( item->x() * currentZoom - c->position() ) > tolerance )
				list << QString( "track %1 clip %2: drawn at %3 for %4, as the scale of the timeline is %5" ).arg( t ).arg( i )
					.arg( item->x() * currentZoom ).arg( c->position() ).arg( currentZoom );
		}
	}
	return list;
}



QString Timeline::viewsReport( const QStringList &mismatches )
{
	QString text;
	QTextStream out( &text );
	out << "==== " << QDateTime::currentDateTime().toString( Qt::ISODate ) << " the clips shown are not where the clips are\n";
	foreach ( const QString &m, mismatches )
		out << "  " << m << "\n";
	out << "zoom " << zoom << ", shown " << currentZoom << ", frame " << scene->getProfile().getVideoFrameDuration() << "\n";
	out << "last event of a move: " << lastMoveEvent << "\n";
	out << "last edits:\n";
	foreach ( const QString &e, recentEdits )
		out << "  " << e << "\n";
	out << "tracks (clip: scene position+length, shown position+length):\n";
	for ( int t = 0; t < scene->tracks.count() && t < tracks.count(); ++t ) {
		for ( int i = 0; i < scene->tracks.at( t )->clipCount(); ++i ) {
			Clip *c = scene->tracks.at( t )->clipAt( i );
			ClipViewItem *item = getClipViewItem( c, t );
			out << "  " << t << "/" << i << " " << c->position() << "+" << c->length();
			if ( item )
				out << "  " << item->getPosition() << "+" << item->getLength();
			out << "\n";
		}
	}
	return text;
}



// mouse buttons down, or a zoom going on: the pictures are not meant to be in step then
void Timeline::checkViews()
{
	if ( !scene || ( QGuiApplication::mouseButtons() & Qt::LeftButton ) || !movingItems.isEmpty() || zoomAnim->state() == QAbstractAnimation::Running ) {
		checkTimer.start();
		return;
	}
	QStringList mismatches = viewMismatches();
	if ( mismatches.isEmpty() )
		return;
	QString dir = QStandardPaths::writableLocation( QStandardPaths::AppLocalDataLocation );
	QDir().mkpath( dir );
	QString path = dir + "/timeline-diagnostic.log";
	QFile file( path );
	if ( file.open( QIODevice::Append | QIODevice::Text ) ) {
		file.write( viewsReport( mismatches ).toUtf8() );
		file.close();
	}
	if ( inconsistencyReported )
		return;
	inconsistencyReported = true;
	QMessageBox *box = new QMessageBox( QMessageBox::Warning, tr("Timeline"),
		tr("The clips shown in the timeline are not where the clips really are: the playback follows the second. "
			"The details were written to this file, please send it:\n%1").arg( QDir::toNativeSeparators( path ) ),
		QMessageBox::Ok, (QWidget*)topParent );
	box->setAttribute( Qt::WA_DeleteOnClose );
	box->setWindowModality( Qt::NonModal );
	box->show();
}



void Timeline::slotUpdateAfterEdit()
{
	updateAfterEdit(true, true);
}



void Timeline::updateLength()
{
	int i, j, maxlen=0;
	
	for ( i = 0; i < tracks.count(); ++i ) {
		TrackViewItem *tv = tracks.at( i );
		QList<QGraphicsItem*> list = tv->childItems();
		for ( j = 0; j < list.count(); ++j ) {
			AbstractViewItem *it = (AbstractViewItem*)list.at( j );
			if ( it->pos().x() + it->rect().width() > maxlen )
				maxlen = it->pos().x() + it->rect().width();
		}
	}
	
	maxlen += MINTRACKLENGTH;
	
	if ( maxlen < viewWidth )
		maxlen = viewWidth;

	for ( i = 0; i < tracks.count(); ++i ) {
		TrackViewItem *tv = tracks.at( i );
		QRectF r = tv->rect();
		r.setWidth( maxlen );
		tracks.at( i )->setRect( r );
	}
	
	QRectF r = ruler->rect();
	r.setWidth( maxlen );
	ruler->setRect( r );
	setSceneRect( 0, 0, maxlen, tracks.count() * (trackHeight() + 1) + RULERHEIGHT );
	updateZone();
}



double Timeline::playheadFrame() const
{
	double d = scene->getProfile().getVideoFrameDuration();
	return qRound64( cursor->x() * currentZoom / d ) * d;
}



void Timeline::markZoneStart()
{
	scene->setZoneIn( playheadFrame() );
	updateZone();
}



void Timeline::markZoneEnd()
{
	scene->setZoneOut( playheadFrame() + scene->getProfile().getVideoFrameDuration() );
	updateZone();
}



void Timeline::clearZone()
{
	scene->clearZone();
	updateZone();
}



void Timeline::updateZone()
{
	double start, end;
	bool zone = scene->getZone( start, end );
	double left = zone ? start / currentZoom : 0, right = zone ? end / currentZoom : 0;
	bool startSet = zone && scene->getZoneIn() >= 0, endSet = zone && scene->getZoneOut() >= 0;
	ruler->setZone( left, right, startSet, endSet );
	// the zoom and the frame rate change the width of a picture, too
	cursor->setFrameWidth( scene->getProfile().getVideoFrameDuration() / currentZoom );
	emit zoneChanged();
	emit overviewChanged();
}



void Timeline::setScene( Scene *s )
{
	int i, j;

	scene = s;
	itemSelected( NULL );

	while ( tracks.count() ) {
		QGraphicsItem *it = tracks.takeFirst();
		removeItem( it );
		delete it;
	}

	for ( i = 0; i < s->tracks.count(); ++i ) {
		addTrack( i, true );
		Track *t = s->tracks[i];
		for ( j = 0; j < t->clipCount(); ++j ) {
			Clip *c = t->clipAt( j );
			ClipViewItem *it = new ClipViewItem( c, currentZoom );
			it->setParentItem( tracks.at( i ) );
			Transition *trans = c->getTransition();
			if ( trans )
				it->updateTransition( trans->length() );	
			clipThumbRequest( it, true );
			clipThumbRequest( it, false );
		}
	}
	
	cursor->setActiveTrack( 0 );
	setCursorPos( 0, true );
	ruler->setFrameDuration( scene->getProfile().getVideoFrameDuration() );
	ruler->setTimeScale(MICROSECOND / zoom);

	updateAfterEdit(false, true);
}



void Timeline::editCopy(ClipBoard *clipboard)
{
	if (!selectedItems.count()) {
		return;
	}
	
	QList< QList<Clip*>* > *list = new QList< QList<Clip*>* >();
	
	for (int i = 0; i < tracks.count(); ++i) {
		list->append(new QList<Clip*>());
	}
	
	for (int i = 0; i < selectedItems.count(); ++i) {
		if (selectedItems.at(i)->data( DATAITEMTYPE ).toInt() == TYPECLIP) {
			ClipViewItem *cv = (ClipViewItem*)selectedItems.at(i);
			Clip *c = cv->getClip();
			int t = getTrack( cv->sceneBoundingRect().topLeft() );
			list->at(t)->append(c);
		}
	}
	
	while (!list->isEmpty() && list->first()->isEmpty()) {
		delete list->takeFirst();
	}
	while (!list->isEmpty() && list->last()->isEmpty()) {
		delete list->takeLast();
	}
	
	clipboard->copyClips(list);
	
	while (!list->isEmpty())
		delete list->takeFirst();
	delete list;
}



void Timeline::editCut(ClipBoard *clipboard)
{
	editCopy(clipboard);

	int n = 0;
	if ( selectedItems.count() ) {
		UndoClipRemove *u = new UndoClipRemove(this);
		for (int i = 0; i < selectedItems.count(); ++i) {
			if (selectedItems.at(i)->data( DATAITEMTYPE ).toInt() == TYPECLIP) {
				++n;
				ClipViewItem *cv = (ClipViewItem*)selectedItems.at(i);
				Clip *c = cv->getClip();
				int t = getTrack( cv->sceneBoundingRect().topLeft() );
				u->append(c, t, scene->getTailTransition(c, t));
			}
		}
		if (n) {
			undoStack->push(u);
		}
		else {
			delete u;
		}
	}
}



void Timeline::editPaste(ClipBoard *clipboard)
{
	QString type = clipboard->getCopyType();

	if (type == "AudioFilter" || type == "VideoFilter") {
		int n = 0;
		if ( selectedItems.count() && !clipboard->getFilters().isEmpty() ) {
			UndoEffectAdd *u = new UndoEffectAdd(this);
			for (int i = 0; i < selectedItems.count(); ++i) {
				if (selectedItems.at(i)->data( DATAITEMTYPE ).toInt() != TYPECLIP)
					continue;
				ClipViewItem *cv = (ClipViewItem*)selectedItems.at(i);
				Clip *c = cv->getClip();
				// each clip gets its own instances
				foreach ( QSharedPointer<Filter> f, clipboard->getFilters() ) {
					int index = -1;
					if ( (f->getIdentifier().startsWith("GL") && !c->getSource()->getProfile().hasVideo())
						|| (!f->getIdentifier().startsWith("GL") && !c->getSource()->getProfile().hasAudio())
					) {
						continue;
					}
					if (f->getIdentifier() == "GLStabilize") {
						if (c->getSource()->getType() != InputBase::FFMPEG) {
							continue;
						}
						// put GLStabilize at top of effect list
						index = 0;
					}
					++n;
					u->append(c, getTrack(cv->sceneBoundingRect().topLeft()), f, index, type == "VideoFilter");
					f->setPosition( c->position() );
					if ( f->getLength() > c->length() )
						f->setLength( c->length() );
					if ( f->getSnap() == Filter::SNAPEND )
						f->setPositionOffset( c->length() - f->getLength() );
					else if ( f->getSnap() == Filter::SNAPSTART )
						f->setPositionOffset( 0 );
					else
						f->setLength( c->length() );
				}
			}
			if (n) {
				if ( clipboard->getFilters().count() > 1 )
					u->setText( tr("Paste effects") );
				undoStack->push(u);
			}
			else {
				delete u;
			}
		}
	}
	else if (type.startsWith("Track")) {
		QList< QList<Clip*>* > *list = clipboard->getClips( topParent->getAllSources(), topParent->getBuiltinSources(), scene );
		
		int activeTrack = cursor->getActiveTrack();
		if (mouseScenePosition.y() >= 0 && mouseScenePosition.x() >= 0) {
			activeTrack = mouseScenePosition.y();
		}
		// the last track of the clips goes to the active one; with no room above it, they start at the first track
		int trackBase = qMax( 0, activeTrack - list->count() + 1 );
		if ( trackBase + list->count() > tracks.count() ) {
			clipboard->deleteClips(list);
			topParent->showStatus( tr("Not enough tracks to paste these clips.") );
			return;
		}
		
		// a timeline is not to be used inside itself
		for ( int i = 0; i < list->count(); ++i ) {
			foreach ( Clip *c, *list->at( i ) ) {
				Scene *inside = c->getSource()->getTimeline();
				if ( inside && (inside == scene || inside->shows( scene )) ) {
					clipboard->deleteClips(list);
					topParent->showStatus( tr("A timeline can not be used inside itself.") );
					return;
				}
			}
		}

		double oldPos = -1;
		for (int i = 0; i < list->count(); ++i) {
			if (list->at(i)->count()) {
				double pos = list->at(i)->first()->position();
				if ( pos < oldPos || oldPos < 0 ) {
					oldPos = pos;
				}
			}
		}
		
		double cursorPos = 0;
		if (mouseScenePosition.y() >= 0 && mouseScenePosition.x() >= 0) {
			cursorPos = mouseScenePosition.x() ;
		}
		else {
			cursorPos = cursor->x();
		}
		cursorPos = (cursorPos * currentZoom) + (scene->getProfile().getVideoFrameDuration() / 4.0);
		double offset = cursorPos - oldPos;
		QList<Clip*> added;
		for (int i = 0; i < list->count(); ++i) {
			QList<Clip*> *track = list->at(i);
			for (int j = 0; j < track->count(); ++j) {
				Clip *c = track->at(j);
				double newPos = c->position() + offset;
				if (scene->canMove( c, c->length(), newPos, trackBase + i )) {
					c->setPosition( newPos );
					scene->addClip(c, trackBase + i);
					added.append(c);
				}
				else {
					while (!added.isEmpty()) {
						scene->removeClip(added.takeFirst());
					}
					clipboard->deleteClips(list);
					topParent->showStatus( tr("No room to paste the clips here.") );
					return;
				}
			}
		}
		
		int n = 0;
		for (int i = 0; i < list->count(); ++i) {
			QList<Clip*> *track = list->at(i);
			for (int j = 0; j < track->count(); ++j) {
				Clip *clip = track->at(j);
				ClipViewItem *cv = new ClipViewItem( clip, currentZoom );
				cv->setParentItem( tracks.at( trackBase + i ) );

				updateStabilize(clip, NULL, false);

				updateTransitions( cv, false );
				clipThumbRequest( cv, true );
				clipThumbRequest( cv, false );
				
				itemSelected( cv, n > 0, n < added.count() - 1 );
				++n;
			}
		}

		UndoClipAdd *u = new UndoClipAdd(this, true);
		for (int i = 0; i < list->count(); ++i) {
			QList<Clip*> *track = list->at(i);
			for (int j = 0; j < track->count(); ++j) {
				Clip *c = track->at(j);
				u->append( c, trackBase + i, scene->getTailTransition(c, trackBase + i));
			}
		}
		undoStack->push(u);

		updateAfterEdit(true, true);
	}
}



void Timeline::addSelectionToTimeline()
{
	bool empty = topParent->getSampler()->isProjectEmpty();
	QList<Source*> list = topParent->getSelectedSources();
	if (!list.count()) {
		return;
	}
	
	double minLength = 0;
	for (int j = 0; j < list.count(); ++j) {
		if (list.at(j)->getType() != InputBase::IMAGE) {
			if (minLength == 0 || list.at(j)->getTrimLength() < minLength) {
				minLength = list.at(j)->getTrimLength();
			}
		}
	}
	
	AddClipsDialog dlg(NULL);
	dlg.exec();
	if ( dlg.result() != QDialog::Accepted ) {
		return;
	}
	AddClipsSettings settings = dlg.getSettings();
	double transitionLength = settings.transition != "none" ? MICROSECOND * settings.transitionDuration / 1000.0 : 0;
	
	int activeTrack = cursor->getActiveTrack();
	double clipPos = cursor->x();
	clipPos = (clipPos * currentZoom) + (scene->getProfile().getVideoFrameDuration() / 4.0);
	
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	
	QList<Clip*> added;
	
	for (int j = 0; j < list.count(); ++j) {
		Source *source = list.at(j);
		double len = (source->getType() == InputBase::IMAGE ? (double)settings.imageDuration * MICROSECOND / 1000.0 : source->getTrimLength());
		Clip *c = scene->createClip( source, clipPos, source->getTrimStart(), len );
		if (scene->canMove( c, c->length(), clipPos, activeTrack )) {
			c->setPosition( clipPos );
			clipPos += c->length() - transitionLength;
			scene->addClip(c, activeTrack);
			if (settings.panAndZoom) {
				QSharedPointer<Filter> f = fc->createVideoFilter( "GLPanZoom" );
				f->setPosition( c->position() );
				f->setLength( c->length() );
				c->videoFilters.append( f.staticCast<GLFilter>() );
			}
			added.append(c);
		}
		else {
			// none is added: the one which does not fit is not kept either, and it is said
			delete c;
			while (!added.isEmpty()) {
				Clip *dc = added.takeFirst();
				scene->removeClip(dc);
				delete dc;
			}
			topParent->showStatus( tr("No room to add the clips here.") );
			return;
		}
	}
	
	clipsAdded( added, activeTrack, empty );
}



// the clips put in the scene: their views, and the undo
void Timeline::clipsAdded( const QList<Clip*> &added, int activeTrack, bool empty )
{
	int n = 0;
	for (int j = 0; j < added.count(); ++j) {
		Clip *clip = added.at(j);
		ClipViewItem *cv = new ClipViewItem( clip, currentZoom );
		cv->setParentItem( tracks.at( activeTrack ) );
		
		updateStabilize(clip, NULL, false);
		
		updateTransitions( cv, false );
		clipThumbRequest( cv, true );
		clipThumbRequest( cv, false );
		
		itemSelected( cv, n > 0, n < added.count() - 1 );
		++n;
	}
	
	UndoClipAdd *u = new UndoClipAdd(this, true);
	for (int j = 0; j < added.count(); ++j) {
		Clip *c = added.at(j);
		u->append( c, activeTrack, scene->getTailTransition(c, activeTrack));
	}
	undoStack->push(u);
	
	updateAfterEdit(true, true);
	if ( empty ) {
		emit clipAddedToTimeline(added.first()->getProfile());
	}
}



bool Timeline::insertTimeline( Scene *other )
{
	// not itself, nor one which shows this one
	if ( other == scene || other->shows( scene ) ) {
		topParent->showStatus( tr("A timeline can not be used inside itself.") );
		return false;
	}

	bool empty = topParent->getSampler()->isProjectEmpty();
	int activeTrack = cursor->getActiveTrack();
	double clipPos = (cursor->x() * currentZoom) + (scene->getProfile().getVideoFrameDuration() / 4.0);
	Source *source = other->source();
	Clip *c = scene->createClip( source, clipPos, source->getTrimStart(), source->getTrimLength() );
	if ( !scene->canMove( c, c->length(), clipPos, activeTrack ) ) {
		delete c;
		topParent->showStatus( tr("No room to put the timeline here.") );
		return false;
	}
	c->setPosition( clipPos );
	scene->addClip( c, activeTrack );
	clipsAdded( QList<Clip*>() << c, activeTrack, empty );
	return true;
}



void Timeline::deleteClips( bool ripple, bool allTracks )
{
	// from the end, so that closing a gap does not move the next ones to delete
	QMultiMap<double, ClipViewItem*> map;
	foreach ( AbstractViewItem *av, selectedItems ) {
		if ( av->data( DATAITEMTYPE ).toInt() == TYPECLIP )
			map.insert( -((ClipViewItem*)av)->getClip()->position(), (ClipViewItem*)av );
	}
	if ( map.isEmpty() )
		return;
	QList<Clip*> clips;
	QList<int> ltracks;
	foreach ( ClipViewItem *cv, map.values() ) {
		clips.append( cv->getClip() );
		ltracks.append( getTrack( cv->sceneBoundingRect().topLeft() ) );
	}

	if ( !ripple ) {
		UndoClipRemove *u = new UndoClipRemove(this);
		for ( int i = 0; i < clips.count(); ++i )
			u->append( clips[i], ltracks[i], scene->getTailTransition(clips[i], ltracks[i]) );
		undoStack->push(u);
		return;
	}

	itemSelected( NULL );
	undoStack->beginMacro( tr("Delete and close the gap") );
	for ( int i = 0; i < clips.count(); ++i ) {
		Clip *c = clips[i];
		int track = ltracks[i];
		QList<int> followerTracks;
		QList<Clip*> followers = scene->rippleFollowers( c, track, allTracks, followerTracks );
		double delta = scene->rippleLimit( followers, followerTracks, track, scene->rippleDeleteDelta( c, track ) );
		UndoClipRemove *u = new UndoClipRemove(this);
		u->append( c, track, scene->getTailTransition(c, track) );
		undoStack->push(u);
		if ( !followers.isEmpty() && delta < 0 )
			undoStack->push( new UndoRipple(this, NULL, track, false, 0, 0, followers, followerTracks, delta) );
	}
	undoStack->endMacro();
}



void Timeline::syncClipView( Clip *clip, int track )
{
	ClipViewItem *cv = getClipViewItem( clip, track );
	if ( !cv )
		return;
	cv->setGeometry( clip->position(), clip->length() );
	cv->updateTransition( clip->getTransition() ? clip->getTransition()->length() : 0 );
}



void Timeline::commandRipple( Clip *clip, int track, bool atStart, double length, QList<Clip*> followers, QList<int> ltracks, double delta )
{
	if ( clip )
		scene->trimClip( clip, atStart, length );
	scene->shiftClips( followers, delta );
	if ( clip ) {
		syncClipView( clip, track );
		ClipViewItem *cv = getClipViewItem( clip, track );
		if ( cv )
			clipThumbRequest( cv, atStart );
	}
	for ( int i = 0; i < followers.count(); ++i )
		syncClipView( followers[i], ltracks[i] );
	updateAfterEdit(true, true);
}



void Timeline::clipItemCanTrim( ClipViewItem *clip, int way, QPointF mouse, double clipStartLen, QPointF clipStartMouse, bool unsnap, bool allTracks )
{
	Clip *c = clip->getClip();
	int track = getTrack( clip->sceneBoundingRect().topLeft() );
	QList<int> ltracks;
	QList<Clip*> followers = scene->rippleFollowers( c, track, allTracks, ltracks );
	if ( movingItems.isEmpty() ) {
		for ( int i = 0; i < followers.count(); ++i ) {
			ClipViewItem *cv = getClipViewItem( followers[i], ltracks[i] );
			if ( !cv )
				continue;
			movingItems.append( cv );
		}
		movingOrigins.clear();
		foreach ( AbstractViewItem *av, movingItems )
			movingOrigins.append( av->getPosition() );
	}

	double move = ( mouse.x() - clipStartMouse.x() ) * currentZoom;
	// the start of the clip stays where it is: its left side moves backward
	double newLength = way == 2 ? clipStartLen + move : clipStartLen - move;
	if ( way == 2 && !unsnap )
		snapResize( clip, way, newLength, mouse.x(), ( clipStartMouse.x() - ((clip->getPosition() + clipStartLen) / currentZoom) ) );
	if ( !scene->canTrim( c, track, way != 2, newLength, allTracks ) )
		return;

	clip->setLength( newLength );
	for ( int i = 0; i < movingItems.count(); ++i )
		placeClipView( (ClipViewItem*)movingItems[i], movingOrigins[i] + newLength - c->length() );
}



void Timeline::clipItemTrimmed( ClipViewItem *clip, int way, bool allTracks )
{
	movingItems.clear();
	movingOrigins.clear();
	Clip *c = clip->getClip();
	int track = getTrack( clip->sceneBoundingRect().topLeft() );
	double delta = clip->getLength() - c->length();
	if ( qAbs( delta ) < scene->getProfile().getVideoFrameDuration() / 4.0 )
		return;
	QList<int> ltracks;
	QList<Clip*> followers = scene->rippleFollowers( c, track, allTracks, ltracks );
	undoStack->push( new UndoRipple(this, c, track, way != 2, c->length(), clip->getLength(), followers, ltracks, delta) );
}



Clip* Timeline::clipAcross( int track, double pts )
{
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;
	Track *t = scene->tracks.at( track );
	for ( int i = 0; i < t->clipCount(); ++i ) {
		Clip *c = t->clipAt( i );
		if ( c->position() < pts - margin && c->position() + c->length() > pts + margin )
			return c;
	}
	return NULL;
}



bool Timeline::canCutAt( int track, double pts )
{
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;
	Track *t = scene->tracks.at( track );
	for ( int i = 1; i < t->clipCount(); ++i ) {
		Clip *previous = t->clipAt( i - 1 );
		if ( t->clipAt( i )->position() < pts - margin && previous->position() + previous->length() > pts + margin )
			return false;
	}
	Clip *c = clipAcross( track, pts );
	return !c || scene->canSplitClip( c, track, pts );
}



void Timeline::moveCursor( double pts )
{
	cursor->setX( pts / currentZoom );
	emit overviewChanged();
}



void Timeline::commandPlayhead( double pts )
{
	topParent->movePlayhead( pts );
}



QString Timeline::placeSource( Source *source, bool overwrite, bool allTracks )
{
	double frame = scene->getProfile().getVideoFrameDuration();
	double margin = frame / 4.0;
	bool empty = topParent->getSampler()->isProjectEmpty();
	int track = qBound( 0, cursor->getActiveTrack(), tracks.count() - 1 );
	double playhead = qMax( cursor->x() * currentZoom, 0.0 );
	double start = nearestPTS( playhead, frame );
	double length = qMax( nearestPTS( source->getTrimLength(), frame ), frame );
	double end = start + length;

	if ( !canCutAt( track, start ) || (overwrite && !canCutAt( track, end )) )
		return tr("Not possible inside a transition. Move the playhead.");

	Clip *clip = scene->createClip( source, start, source->getTrimStart(), source->getTrimLength() );
	undoStack->beginMacro( overwrite ? tr("Overwrite") : tr("Insert") );

	Clip *across = clipAcross( track, start );
	if ( across )
		splitClip( getClipViewItem( across, track ), start );

	if ( overwrite ) {
		across = clipAcross( track, end );
		if ( across )
			splitClip( getClipViewItem( across, track ), end );
		// what is left in the place of the new clip
		Track *t = scene->tracks.at( track );
		UndoClipRemove *u = new UndoClipRemove(this);
		int n = 0;
		for ( int i = 0; i < t->clipCount(); ++i ) {
			Clip *c = t->clipAt( i );
			if ( c->position() > start - margin && c->position() + c->length() < end + margin ) {
				u->append( c, track, scene->getTailTransition( c, track ) );
				++n;
			}
		}
		if ( n )
			undoStack->push( u );
		else
			delete u;
	}
	else {
		QList<Clip*> followers;
		QList<int> ltracks;
		for ( int i = 0; i < scene->tracks.count(); ++i ) {
			if ( i != track && !allTracks )
				continue;
			Track *t = scene->tracks.at( i );
			bool following = false;
			for ( int j = 0; j < t->clipCount(); ++j ) {
				Clip *c = t->clipAt( j );
				Clip *previous = j > 0 ? t->clipAt( j - 1 ) : NULL;
				// one joined by a transition to a clip which stays does not move
				if ( !following )
					following = c->position() > start - margin
						&& !(i != track && previous && previous->position() + previous->length() > c->position() + margin);
				if ( following ) {
					followers.append( c );
					ltracks.append( i );
				}
			}
		}
		if ( !followers.isEmpty() )
			undoStack->push( new UndoRipple(this, NULL, track, false, 0, 0, followers, ltracks, length) );
	}

	UndoClipAdd *add = new UndoClipAdd(this, false);
	add->append( clip, track, NULL );
	undoStack->push( add );
	// ready for the next one
	undoStack->push( new UndoPlayhead(this, playhead, end) );
	undoStack->endMacro();

	if ( empty )
		emit clipAddedToTimeline( clip->getProfile() );
	return QString();
}



void Timeline::clipItemCanRoll( ClipViewItem *clip, int way, QPointF mouse, QPointF clipStartMouse, bool unsnap )
{
	Clip *c = clip->getClip();
	int track = getTrack( clip->sceneBoundingRect().topLeft() );
	Clip *partner = scene->rollPartner( c, track, way != 2 );
	if ( !partner )
		return;
	ClipViewItem *other = getClipViewItem( partner, track );
	if ( movingItems.isEmpty() )
		movingItems.append( other );
	Clip *left = way == 2 ? c : partner, *right = way == 2 ? partner : c;

	double delta = ( mouse.x() - clipStartMouse.x() ) * currentZoom;
	if ( !unsnap ) {
		// the dragged end snaps, but not on the neighbour which follows
		double edge = ( way == 2 ? c->length() : c->position() ) + delta;
		double itemX = clipStartMouse.x() - ( (way == 2 ? c->position() + c->length() : c->position()) / currentZoom );
		snapResize( clip, way, edge, mouse.x(), itemX );
		delta = edge - ( way == 2 ? c->length() : c->position() );
	}
	delta = scene->rollLimit( left, right, track, delta );

	ClipViewItem *leftView = way == 2 ? clip : other, *rightView = way == 2 ? other : clip;
	leftView->setLength( left->length() + delta );
	rightView->setLength( right->length() - delta );
	placeClipView( rightView, right->position() + delta );
}



void Timeline::clipItemRolled( ClipViewItem *clip, int way )
{
	if ( movingItems.isEmpty() )
		return;
	ClipViewItem *other = (ClipViewItem*)movingItems.first();
	movingItems.clear();
	int track = getTrack( clip->sceneBoundingRect().topLeft() );
	ClipViewItem *leftView = way == 2 ? clip : other, *rightView = way == 2 ? other : clip;
	Clip *left = leftView->getClip(), *right = rightView->getClip();
	double delta = leftView->getLength() - left->length();
	if ( qAbs( delta ) < scene->getProfile().getVideoFrameDuration() / 4.0 )
		return;
	undoStack->push( new UndoRoll(this, left, right, track, delta) );
}



void Timeline::commandRoll( Clip *left, Clip *right, int track, double delta )
{
	scene->roll( left, right, delta );
	syncClipView( left, track );
	syncClipView( right, track );
	ClipViewItem *cv = getClipViewItem( left, track );
	if ( cv )
		clipThumbRequest( cv, false );
	cv = getClipViewItem( right, track );
	if ( cv )
		clipThumbRequest( cv, true );
	updateAfterEdit(true, true);
}



void Timeline::clipItemSlip( ClipViewItem *clip, QPointF mouse, QPointF clipStartMouse )
{
	Clip *c = clip->getClip();
	if ( !c->getSource()->isTimed() )
		return;
	if ( slipping != c ) {
		slipping = c;
		slipOrigin = c->start();
	}
	c->setStart( slipOrigin );
	double start = scene->slipStart( c, ( mouse.x() - clipStartMouse.x() ) * currentZoom );
	// the waveform and the pictures of the clip follow at once
	c->setStart( start );
	clip->update();
	double moved = (start - slipOrigin) / MICROSECOND;
	topParent->showMessage( tr("Slip: %1 s").arg( QString( moved > 0 ? "+" : "" ) + QLocale().toString( moved, 'f', 2 ) ) );
}



void Timeline::clipItemSlipped( ClipViewItem *clip )
{
	Clip *c = clip->getClip();
	if ( slipping != c )
		return;
	slipping = NULL;
	double start = c->start();
	c->setStart( slipOrigin );
	if ( start != slipOrigin )
		undoStack->push( new UndoSlip(this, c, getTrack( clip->sceneBoundingRect().topLeft() ), slipOrigin, start) );
}



void Timeline::commandSlip( Clip *clip, int track, double start )
{
	scene->slip( clip, start );
	ClipViewItem *cv = getClipViewItem( clip, track );
	if ( cv ) {
		clipThumbRequest( cv, true );
		clipThumbRequest( cv, false );
		cv->update();
	}
	updateAfterEdit(true, false);
}



void Timeline::refreshThumbs( Source *source )
{
	for ( int t = 0; t < tracks.count(); ++t ) {
		foreach ( QGraphicsItem *it, tracks.at( t )->childItems() ) {
			if ( it->data( DATAITEMTYPE ).toInt() != TYPECLIP )
				continue;
			ClipViewItem *cv = (ClipViewItem*)it;
			if ( cv->getClip()->getSource() == source ) {
				clipThumbRequest( cv, true );
				clipThumbRequest( cv, false );
			}
		}
	}
}



void Timeline::splitCurrentClip()
{
	ClipViewItem *cv = getSelectedClip();
	if ( cv )
		splitClip( cv, cursor->x() * currentZoom );
}



void Timeline::splitClip( ClipViewItem *cv, double cursor_pts )
{
	Clip *current_clip = cv->getClip();
	int t = getTrack( cv->sceneBoundingRect().topLeft() );
	if (!scene->canSplitClip(current_clip, t, cursor_pts)) {
		return;
	}
	Clip *dup = scene->duplicateClip(current_clip);
	Transition *startTrans = current_clip->getTransition() ? new Transition(current_clip->getTransition()) : NULL;
	Transition *trans = scene->getTailTransition(current_clip, t);
	Transition *tail = trans ? new Transition(trans) : NULL;
	updateTransitions(cv, true);
	itemSelected(NULL);
	removeItem(cv);
	delete cv;
	updateStabilize( current_clip, NULL, true);
	scene->removeClip(current_clip);
	scene->addClip(dup, t);
	if (startTrans) {
		dup->setTransition(new Transition(startTrans));
	}
	if (tail) {
		Clip *next = scene->getTailClip(dup, t);
		next->setTransition(new Transition(tail));
	}
	Clip *c = scene->sceneSplitClip( dup, t, cursor_pts );
	UndoClipSplit *u = new UndoClipSplit(this, current_clip, dup, c, t, startTrans, tail, true);
	undoStack->push(u);
	if (tail) {
		delete tail;
	}
	if (startTrans) {
		delete startTrans;
	}
	ClipViewItem *cv1 = new ClipViewItem( dup, currentZoom );
	cv1->setParentItem( tracks.at( t ) );
	updateTransitions(cv1, false);
	ClipViewItem *cv2 = new ClipViewItem( c, currentZoom );
	cv2->setParentItem( tracks.at( t ) );
	updateTransitions(cv2, false);
	itemSelected( cv2 );
	clipThumbRequest( cv1, true );
	clipThumbRequest( cv1, false );
	clipThumbRequest( cv2, true );
	clipThumbRequest( cv2, false );

	updateAfterEdit(true, false);
}



void Timeline::addFilter( ClipViewItem *clip, QString fx, int index )
{
	bool isVideo = true;
	Clip *c = clip->getClip();

	if ( fx == "GLStabilize" && c->getSource()->getType() != InputBase::FFMPEG ) {
		return;
	}
	
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QSharedPointer<Filter> f = fc->createVideoFilter(fx);
	if ( !f.isNull() ) {
		if ( !c->getSource()->getProfile().hasVideo() ) {
			return;
		}
	}
	else {
		if ( !c->getSource()->getProfile().hasAudio() ) {
			return;
		}
		f = fc->createAudioFilter(fx);
		isVideo = false;
	}
	
	if ( f.isNull() ) {
		return;
	}
	
	f->setPosition( c->position() );
	if ( f->getLength() > c->length() ) {
		f->setLength( c->length() );
	}
	if ( f->getSnap() == Filter::SNAPEND ) {
		f->setPositionOffset( c->length() - f->getLength() );
	}
	else if ( f->getSnap() == Filter::SNAPSTART ) {
		f->setPositionOffset( 0 );
	}
	else {
		f->setLength( c->length() );
	}
	
	UndoEffectAdd *u = new UndoEffectAdd(this);
	u->append( c, getTrack(clip->sceneBoundingRect().topLeft()), f, index, isVideo );
	undoStack->push(u);
}



// effects of one clip, all video or all audio
void Timeline::filtersDeleted( Clip *c, QList< QSharedPointer<Filter> > filters )
{
	ClipViewItem *cv = getClipViewItem(c, -1);
	UndoEffectRemove *u = new UndoEffectRemove(this);
	int n = 0;

	// in the order of the list, so that undoing puts each one back at its place
	for ( int video = 1; video >= 0; --video ) {
		int count = video ? c->videoFilters.count() : c->audioFilters.count();
		for ( int i = 0; i < count; ++i ) {
			QSharedPointer<Filter> f;
			if ( video )
				f = c->videoFilters.at( i );
			else
				f = c->audioFilters.at( i );
			if ( filters.contains( f ) ) {
				u->append(c, getTrack(cv->sceneBoundingRect().topLeft()), f, i, video);
				++n;
			}
		}
	}

	if ( !n ) {
		delete u;
		return;
	}
	if ( n > 1 )
		u->setText( tr("Remove effects") );
	undoStack->push(u);
}



void Timeline::filtersBypassed( Clip *c, QList< QSharedPointer<Filter> > filters, bool bypass )
{
	QList< QSharedPointer<Filter> > changed;
	foreach ( QSharedPointer<Filter> f, filters ) {
		if ( f->isBypassed() != bypass )
			changed.append( f );
	}
	if ( changed.isEmpty() )
		return;
	UndoEffectBypass *u = new UndoEffectBypass( this, c, changed, bypass );
	if ( changed.count() > 1 )
		u->setText( bypass ? tr("Disable effects") : tr("Enable effects") );
	undoStack->push( u );
}



void Timeline::filterReordered( Clip *c, bool video, int index, int newIndex )
{
	ClipViewItem *cv = getSelectedClip();
	if ( cv ) {
		if (cv->getClip() != c) {
			cv = getClipViewItem(c, -1);
		}
		if (cv) {
			UndoEffectReorder *u = new UndoEffectReorder(this, c, getTrack( cv->sceneBoundingRect().topLeft() ), index, newIndex, video);
			undoStack->push(u);
		}
	}
}



void Timeline::addPreset( Clip *clip, int row )
{
	foreach ( QSharedPointer<GLFilter> f, topParent->presetFilters( row, clip->position(), clip->length(), true ) )
		clip->videoFilters.append( f );
}



// The transition of the timeline under a point, if what is dragged is a transition of the lists. It is looked for here and not by the
// items: the view takes its margin for a part of the viewport when it says what is under the cursor, and the items are missed.
TransitionViewItem* Timeline::transitionDropTarget( const QMimeData *mime, const QPointF &pos, bool &video, QString &identifier )
{
	video = mime->hasFormat( MIMETYPETRANSITIONVIDEO );
	if ( !video && !mime->hasFormat( MIMETYPETRANSITIONAUDIO ) )
		return NULL;
	identifier.clear();
	foreach ( QGraphicsItem *item, items( pos, Qt::IntersectsItemShape, Qt::DescendingOrder ) ) {
		if ( item->data( DATAITEMTYPE ).toInt() == TYPETRANSITION )
			return (TransitionViewItem*)item;
	}
	return NULL;
}



// The clip of the timeline under a point, for an effect of the list dragged over it. Looked for here for the same reason.
ClipViewItem* Timeline::effectDropTarget( const QMimeData *mime, const QPointF &pos )
{
	if ( !mime->hasFormat( MIMETYPEEFFECT ) )
		return NULL;
	foreach ( QGraphicsItem *item, items( pos, Qt::IntersectsItemShape, Qt::DescendingOrder ) ) {
		if ( item->data( DATAITEMTYPE ).toInt() == TYPECLIP )
			return (ClipViewItem*)item;
	}
	return NULL;
}



int Timeline::presetDragged( const QMimeData *mime ) const
{
	if ( !mime->hasFormat( MIMETYPESOURCE ) )
		return -1;
	// "row PRESET": not the several rows of a group
	QString t = QString::fromLatin1( mime->data( MIMETYPESOURCE ) );
	int i = t.indexOf( " " );
	bool ok = false;
	int row = i > 0 ? t.left( i ).toInt( &ok ) : -1;
	return ok && t.mid( i + 1 ).trimmed() == "PRESET" ? row : -1;
}



ClipViewItem* Timeline::presetDropTarget( const QMimeData *mime, const QPointF &pos )
{
	if ( presetDragged( mime ) < 0 )
		return NULL;
	foreach ( QGraphicsItem *item, items( pos, Qt::IntersectsItemShape, Qt::DescendingOrder ) ) {
		if ( item->data( DATAITEMTYPE ).toInt() == TYPECLIP && item != droppedCut.clipItem ) {
			ClipViewItem *cv = (ClipViewItem*)item;
			// they are video effects
			return cv->getClip()->getSource()->getProfile().hasVideo() ? cv : NULL;
		}
	}
	return NULL;
}



void Timeline::dropPreset( ClipViewItem *target, int row )
{
	Clip *c = target->getClip();
	Preset preset = topParent->presetAt( row );
	if ( preset.key.isEmpty() )
		return;
	// as they were on the clip they were saved from, in proportion to its length; the fades stay at its start and its end
	QList< QSharedPointer<GLFilter> > filters = topParent->presetFilters( row, c->position(), c->length(), true );
	if ( filters.isEmpty() )
		return;
	UndoEffectAdd *u = new UndoEffectAdd(this);
	int track = getTrack( target->sceneBoundingRect().topLeft() );
	foreach ( QSharedPointer<GLFilter> f, filters )
		u->append( c, track, f, -1, true );
	u->setText( tr("Add %1").arg( preset.displayName() ) );
	undoStack->push(u);
}



// what dragLeaveEvent does to the clip being made of what is dragged
void Timeline::hideDroppedCut()
{
	if ( !droppedCut.clip )
		return;
	if ( droppedCut.shown ) {
		itemSelected( NULL );
		updateTransitions( droppedCut.clipItem, true );
		removeItem( droppedCut.clipItem );
	}
	droppedCut.destroy();
}



void Timeline::dragEnterEvent( QGraphicsSceneDragDropEvent *event )
{
	const QMimeData *mimeData = event->mimeData();
	if ( mimeData->hasFormat( MIMETYPEEFFECT ) ) {
		event->accept();
		return;
	}
	if ( mimeData->hasFormat( MIMETYPETRANSITIONVIDEO ) || mimeData->hasFormat( MIMETYPETRANSITIONAUDIO ) ) {
		// refused only when it is over something else, as the drag would end at once
		event->accept();
		return;
	}
	// over a clip, a compound effect goes to it; it makes a clip only where there is none, and if it has a base
	int presetRow = presetDragged( mimeData );
	if ( presetRow >= 0 ) {
		if ( presetDropTarget( mimeData, event->scenePos() ) || topParent->presetAt( presetRow ).needsClip() ) {
			// the move says where
			event->accept();
			return;
		}
	}
	QString t;
	if ( mimeData->formats().contains( MIMETYPESOURCE ) )
		t = mimeData->data( MIMETYPESOURCE ).data();
	int i = t.indexOf( " " );
	if ( i != -1 && t.left( i ).contains( ',' ) ) {
		if ( droppedGroup.isEmpty() && !startGroupDrag( t.left( i ), mimeData->formats().at( 0 ), t.mid( i + 1 ).trimmed() ) )
			return;
		moveGroupDrag( event->scenePos() );
		event->accept();
		return;
	}
	if ( i != -1 ) {
		bool ok = false;
		int index = t.left( i ).toInt( &ok );
		if ( ok ) {
			double start, len;
			QString filename = t.remove( 0, i ).trimmed();
			int preset;
			Source* source = topParent->getDroppedCut( index, mimeData->formats().at( 0 ), filename, start, len, &preset );
			if ( source ) {
				if ( !droppedCut.clip ) {
					double newPos = event->scenePos().x() * currentZoom;
					if ( newPos < 0 )
						newPos = 0;
					
					droppedCut.clip = scene->createClip( source, newPos, start, len );
					if ( preset >= 0 )
						addPreset( droppedCut.clip, preset );
					droppedCut.clipItem = new ClipViewItem( droppedCut.clip, currentZoom );
					droppedCut.enterPos = event->scenePos().x() - ( droppedCut.clipItem->getPosition() / currentZoom );
					snapMove( droppedCut.clipItem, newPos, event->scenePos().x(), droppedCut.enterPos );
					if ( newPos < 0 )
						newPos = 0;

					int newTrack = getTrack( event->scenePos() );
					if ( newTrack < 0 )
						return;
					if ( scene->canMove( droppedCut.clip, droppedCut.clip->length(), newPos, newTrack ) ) {
						itemSelected( droppedCut.clipItem );
						droppedCut.shown = true;
						droppedCut.clipItem->setParentItem( tracks.at( newTrack ) );
						droppedCut.clipItem->setPosition( newPos );
						droppedCut.clip->setPosition( newPos );
						updateTransitions( droppedCut.clipItem, false );
					}
				}
				event->accept();
				return;
			}
		}
	}
	QGraphicsScene::dragEnterEvent( event );
}



void Timeline::dragMoveEvent( QGraphicsSceneDragDropEvent *event )
{
	if ( event->mimeData()->hasFormat( MIMETYPEEFFECT ) ) {
		event->setAccepted( effectDropTarget( event->mimeData(), event->scenePos() ) != NULL );
		return;
	}
	int presetRow = presetDragged( event->mimeData() );
	if ( presetRow >= 0 ) {
		if ( presetDropTarget( event->mimeData(), event->scenePos() ) ) {
			// no clip is made then
			hideDroppedCut();
			event->accept();
			return;
		}
		if ( topParent->presetAt( presetRow ).needsClip() ) {
			event->ignore();
			return;
		}
		// left the clip: the one to make is there again
		if ( !droppedCut.clip )
			dragEnterEvent( event );
	}
	bool isVideo;
	QString identifier;
	if ( event->mimeData()->hasFormat( MIMETYPETRANSITIONVIDEO ) || event->mimeData()->hasFormat( MIMETYPETRANSITIONAUDIO ) ) {
		TransitionViewItem *target = transitionDropTarget( event->mimeData(), event->scenePos(), isVideo, identifier );
		if ( target ) {
			event->setDropAction( Qt::CopyAction );
			event->accept();
		}
		else
			event->ignore();
		return;
	}
	if ( !droppedGroup.isEmpty() ) {
		moveGroupDrag( event->scenePos() );
		return;
	}
	if ( droppedCut.clip ) {
		double newPos = event->scenePos().x() * currentZoom;
		
		snapMove( droppedCut.clipItem, newPos, event->scenePos().x(), droppedCut.enterPos );
		
		if ( newPos < 0 )
			newPos = 0;

		int newTrack = getTrack( event->scenePos() );
		int itemTrack = getTrack( droppedCut.clipItem->sceneBoundingRect().topLeft() );
		if ( newTrack < 0 ) {
			if ( !droppedCut.shown )
				return;
			newTrack = itemTrack;
		}
		if ( scene->canMove( droppedCut.clip, droppedCut.clip->length(), newPos, newTrack ) ) {
			if ( !droppedCut.shown ) {
				droppedCut.shown = true;
				itemSelected( droppedCut.clipItem );
			}
			else
				updateTransitions( droppedCut.clipItem, true );
			droppedCut.clipItem->setParentItem( tracks.at( newTrack ) );
			droppedCut.clipItem->setPosition( newPos );
			droppedCut.clip->setPosition( newPos );
			updateTransitions( droppedCut.clipItem, false );
		}
	}
	else
		QGraphicsScene::dragMoveEvent( event );
}



void Timeline::dragLeaveEvent( QGraphicsSceneDragDropEvent *event )
{
	if ( !droppedGroup.isEmpty() ) {
		destroyGroupDrag();
		return;
	}
	if ( droppedCut.clip )
		hideDroppedCut();
	else
		QGraphicsScene::dragLeaveEvent( event );
}



void Timeline::dropEvent( QGraphicsSceneDragDropEvent *event )
{
	if ( event->mimeData()->hasFormat( MIMETYPEEFFECT ) ) {
		ClipViewItem *target = effectDropTarget( event->mimeData(), event->scenePos() );
		if ( target ) {
			addFilter( target, QString::fromLatin1( event->mimeData()->data( MIMETYPEEFFECT ) ) );
			event->accept();
		}
		else
			event->ignore();
		return;
	}
	int presetRow = presetDragged( event->mimeData() );
	if ( presetRow >= 0 ) {
		ClipViewItem *target = presetDropTarget( event->mimeData(), event->scenePos() );
		if ( target ) {
			hideDroppedCut();
			dropPreset( target, presetRow );
			event->accept();
			return;
		}
		// no clip, no base: nothing to make
		if ( topParent->presetAt( presetRow ).needsClip() ) {
			event->ignore();
			return;
		}
	}
	bool isVideo;
	QString identifier;
	if ( event->mimeData()->hasFormat( MIMETYPETRANSITIONVIDEO ) || event->mimeData()->hasFormat( MIMETYPETRANSITIONAUDIO ) ) {
		TransitionViewItem *target = transitionDropTarget( event->mimeData(), event->scenePos(), isVideo, identifier );
		if ( target ) {
			identifier = QString::fromLatin1( event->mimeData()->data( isVideo ? MIMETYPETRANSITIONVIDEO : MIMETYPETRANSITIONAUDIO ) );
			dropTransition( target, identifier, isVideo );
			event->accept();
		}
		else
			event->ignore();
		return;
	}
	if ( !droppedGroup.isEmpty() ) {
		dropGroupDrag();
		return;
	}
	if ( droppedCut.clip ) {
		if ( droppedCut.shown ) {
			bool empty = topParent->getSampler()->isProjectEmpty();
			int t = getTrack( droppedCut.clipItem->sceneBoundingRect().topLeft() );
			scene->addClip( droppedCut.clip, t );
			UndoClipAdd *u = new UndoClipAdd(this, true);
			u->append(droppedCut.clip, t, scene->getTailTransition(droppedCut.clip, t));
			undoStack->push(u);
			clipThumbRequest( droppedCut.clipItem, true );
			clipThumbRequest( droppedCut.clipItem, false );
			emit updateFrame();
			updateAfterEdit(false, true);
			if ( empty ) {
				emit clipAddedToTimeline(droppedCut.clip->getProfile());
			}
			emit clipsDropped();
			droppedCut.reset();
		}
		else {
			droppedCut.destroy();
		}
	}
	else
		QGraphicsScene::dropEvent( event );
}



bool Timeline::startGroupDrag( const QString &rows, const QString &mime, const QString &filename )
{
	foreach ( const QString &row, rows.split( ',' ) ) {
		double start, len;
		Source *source = topParent->getDroppedCut( row.toInt(), mime, filename, start, len );
		if ( !source )
			continue;
		DroppedCut cut;
		cut.clip = scene->createClip( source, 0, start, len );
		cut.clipItem = new ClipViewItem( cut.clip, currentZoom );
		droppedGroup.append( cut );
	}
	if ( droppedGroup.isEmpty() )
		return false;
	droppedGroup[0].enterPos = 0;
	return true;
}



void Timeline::moveGroupDrag( const QPointF &scenePos )
{
	DroppedCut &first = droppedGroup[0];
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;
	double newPos = qMax( scenePos.x() * currentZoom, 0.0 );

	// no snapping on the other clips of the group
	for ( int i = 1; i < droppedGroup.count(); ++i )
		movingItems.append( droppedGroup[i].clipItem );
	snapMove( first.clipItem, newPos, scenePos.x(), first.enterPos );
	movingItems.clear();
	newPos = nearestPTS( qMax( newPos, 0.0 ), scene->getProfile().getVideoFrameDuration() );

	int track = getTrack( scenePos );
	if ( track < 0 )
		return;
	// the group needs a free place: no transition is made without asking
	double end = newPos;
	foreach ( const DroppedCut &cut, droppedGroup )
		end += cut.clip->length();
	Track *t = scene->tracks.at( track );
	for ( int i = 0; i < t->clipCount(); ++i ) {
		Clip *c = t->clipAt( i );
		if ( c->position() < end - margin && c->position() + c->length() > newPos + margin )
			return;
	}

	bool wasShown = first.shown;
	double position = newPos;
	for ( int i = 0; i < droppedGroup.count(); ++i ) {
		DroppedCut &cut = droppedGroup[i];
		cut.shown = true;
		cut.clip->setPosition( position );
		cut.clipItem->setParentItem( tracks.at( track ) );
		cut.clipItem->setPosition( position );
		position += cut.clip->length();
	}
	if ( !wasShown ) {
		for ( int i = 0; i < droppedGroup.count(); ++i )
			itemSelected( droppedGroup[i].clipItem, i > 0, i < droppedGroup.count() - 1 );
	}
}



void Timeline::hideGroupDrag()
{
	if ( !droppedGroup.isEmpty() && droppedGroup[0].shown ) {
		itemSelected( NULL );
		foreach ( const DroppedCut &cut, droppedGroup )
			removeItem( cut.clipItem );
	}
}



void Timeline::destroyGroupDrag()
{
	hideGroupDrag();
	while ( !droppedGroup.isEmpty() )
		droppedGroup.takeFirst().destroy();
}



void Timeline::dropGroupDrag()
{
	if ( !droppedGroup[0].shown ) {
		destroyGroupDrag();
		return;
	}
	bool empty = topParent->getSampler()->isProjectEmpty();
	int t = getTrack( droppedGroup[0].clipItem->sceneBoundingRect().topLeft() );
	UndoClipAdd *u = new UndoClipAdd(this, true);
	foreach ( const DroppedCut &cut, droppedGroup ) {
		scene->addClip( cut.clip, t );
		u->append( cut.clip, t, scene->getTailTransition( cut.clip, t ) );
		clipThumbRequest( cut.clipItem, true );
		clipThumbRequest( cut.clipItem, false );
	}
	undoStack->push(u);
	Profile profile = droppedGroup[0].clip->getProfile();
	// they belong to the timeline now
	droppedGroup.clear();
	emit updateFrame();
	updateAfterEdit(false, true);
	if ( empty ) {
		emit clipAddedToTimeline(profile);
	}
	emit clipsDropped();
}



void Timeline::clipThumbRequest( ClipViewItem *it, bool start )
{
	Clip *c = it->getClip();
	// not a file
	if ( c->getType() == InputBase::TIMELINE )
		return;
	double pts = c->start();
	bool neg = c->getSpeed() < 0;
	if ( (neg && start) || (!neg && !start) ) {
		pts = c->start() + (c->length() * qAbs(c->getSpeed())) - c->getProfile().getVideoFrameDuration();
	}

	topParent->clipThumbRequest( ThumbRequest( (void*)it, c->getType(), c->sourcePath(), c->getProfile(), pts ) );
}



void Timeline::thumbResultReady( ThumbRequest result )
{
	if ( !result.thumb.isNull() && result.caller != NULL ) {
		ClipViewItem *it = (ClipViewItem*)result.caller;
		if ( items().contains( it ) ) {
			ClipViewItem *selected = getSelectedClip();
			if ( it->setThumb( result ) && it == selected )
				emit clipSelected( selected );
		}
	}
}



void Timeline::updateStabilize(Clip *clip, Filter *f, bool stop)
{
	if (stop) {
		for ( int i = 0; i < clip->videoFilters.count(); ++i ) {
			QSharedPointer<Filter> filter = clip->videoFilters.at( i );
			if ( filter->getIdentifier() == "GLStabilize" && (!f || filter.data() == f) ) {
				filter.staticCast<GLStabilize>()->filterRemoved();
			}
		}
	}
	else {
		for ( int i = 0; i < clip->videoFilters.count(); ++i ) {
			QSharedPointer<Filter> filter = clip->videoFilters.at( i );
			if ( filter->getIdentifier() == "GLStabilize" && (!f || filter.data() == f) ) {
				filter.staticCast<GLStabilize>()->setSource(clip->getSource());
			}
		}
	}
}



void Timeline::commandAddClip(QList<Clip*> clips, QList<int> ltracks, QList<Transition*> tails)
{
	QList<ClipViewItem*> cvs;
	for (int i = 0; i < clips.count(); ++i) {
		int track = ltracks.at(i);
		Clip *clip = clips.at(i);
		
		ClipViewItem *cv = new ClipViewItem( clip, currentZoom );
		cvs.append(cv);
		cv->setParentItem( tracks.at( track ) );
		scene->addClip( clip, track );

		updateStabilize(clip, NULL, false);

		updateTransitions( cv, false );
		clipThumbRequest( cv, true );
		clipThumbRequest( cv, false );
	}
	// reset transitions after all clips have been added.
	for (int i = 0; i < clips.count(); ++i) {
		int track = ltracks.at(i);
		Clip *clip = clips.at(i);
		Transition *tail = tails.at(i);

		Clip *next = scene->getTailClip(clip, track);
		if (next) {
			next->setTransition(tail ? new Transition(tail) : NULL);
		}
	}
	for (int i = 0; i < cvs.count(); ++i) {
		itemSelected( cvs.at(i), i > 0, i < cvs.count() - 1 );
	}
	
	updateAfterEdit(true, true);
}



void Timeline::commandRemoveClip(QList<Clip*> clips, QList<int> ltracks)
{
	dragStarts();
	itemSelected( NULL );
	for (int i = 0; i < clips.count(); ++i) {
		int track = ltracks.at(i);
		Clip *clip = clips.at(i);
		
		ClipViewItem *cv = getClipViewItem(clip, track);
		if (cv) {
			updateStabilize(clip, NULL, true);
			// the views of its transition and of the one of the clip after it, which updateTransitions() looks for by their place:
			// far zoomed out they are not found
			Clip *nextClip = scene->getTailClip( clip, track );
			ClipViewItem *next = nextClip ? getClipViewItem( nextClip, track ) : NULL;
			if ( scene->removeClip( cv->getClip() ) ) {
				updateTransitions( cv, true );
				cv->updateTransition( 0 );
				if ( next && !nextClip->getTransition() )
					next->updateTransition( 0 );
				removeItem( cv );
				delete cv;
			}
		}
	}
	
	QTimer::singleShot(500, this, SLOT(slotUpdateAfterEdit()));
}



void Timeline::commandMoveClip(Clip *clip, bool multi, int oldTrack, int newTrack, double pos, Transition *trans, Transition *tail)
{
	noteEdit( QString( "command of a move (undo, redo): multi %1, track %2 to %3, from %4 to %5" ).arg( multi ).arg( oldTrack ).arg( newTrack )
		.arg( clip->position() ).arg( pos ) );
	ClipViewItem *cv = getClipViewItem(clip, oldTrack);
	if ( cv ) {
		updateTransitions( cv, true );
		if (multi) {
			double start = clip->position();
			double delta = pos - start;
			scene->moveMulti( clip, newTrack, pos );
			QList<QGraphicsItem*> list = tracks.at( newTrack )->childItems();
			for ( int i = 0; i < list.count(); ++i ) {
				QGraphicsItem *it = list.at( i );
				if ( it->data( DATAITEMTYPE ).toInt() >= TYPECLIP ) {
					AbstractViewItem *av = (AbstractViewItem*)it;
					if ( av->getPosition() < start )
						continue;
					av->moveDelta( delta );
				}
			}
		}
		else {
			scene->move( clip, oldTrack, pos, newTrack );
			cv->setParentItem( tracks.at( newTrack ) );
			cv->setCuts( clip->position(), clip->length(), zoom );
		}
		clip->setTransition(trans ? new Transition(trans) : NULL);
		if (!multi) {
			Clip *next = scene->getTailClip(clip, newTrack);
			if (next) {
				next->setTransition(tail ? new Transition(tail) : NULL);
			}
		}
		updateTransitions( cv, false );
		
		updateAfterEdit(true, true);
	}
}



void Timeline::commandResizeClip(Clip *clip, bool resizeStart, int track, double position, double length, Transition *trans)
{
	ClipViewItem *cv = getClipViewItem(clip, track);
	if ( cv ) {
		if (resizeStart) {
			scene->resizeStart( clip, position, length, track );
			clip->setTransition(trans ? new Transition(trans) : NULL);
			updateTransitions( cv, true );
			cv->setGeometry( position, length );
			updateTransitions( cv, false );
		}
		else {
			scene->resize( clip, length, track );
			Clip *next = scene->getTailClip(clip, track);
			if (next) {
				next->setTransition(trans ? new Transition(trans) : NULL);
			}
			updateTransitions( cv, true );
			cv->setLength( length );
			updateTransitions( cv, false );
		}
		clipThumbRequest( cv, resizeStart );
		
		updateAfterEdit(true, true);
	}
}



void Timeline::commandClipSpeed(Clip *c, int track, double speed, double length, Transition *tail)
{
	ClipViewItem *cv = getClipViewItem(c, track);
	c->setSpeed( qAbs(speed) );
	updateTransitions( cv, true );
	cv->setLength( length );
	updateTransitions( cv, false );
	scene->resize( c, length, track );
	Clip *next = scene->getTailClip(c, track);
	if (next) {
		next->setTransition(tail ? new Transition(tail) : NULL);
	}
	// set the real speed now
	c->setSpeed( speed );
	clipThumbRequest( cv, true );
	clipThumbRequest( cv, false );
	// force scene update
	scene->changed();

	updateAfterEdit(true, true);
}



void Timeline::commandSplitClip(Clip *c, Clip *c1, Clip *c2, int track, Transition *trans, Transition *tail, bool redo)
{
	itemSelected( NULL );
	if (redo) {
		ClipViewItem *cv = getClipViewItem(c, track);
		updateTransitions( cv, true );
		removeItem(cv);
		delete cv;
		updateStabilize(c, NULL, true);
		scene->removeClip(c);
		updateStabilize(c1, NULL, false);
		scene->addClip(c1, track);
		updateStabilize(c2, NULL, false);
		scene->addClip(c2, track);
		if (trans) {
			c1->setTransition(new Transition(trans));
		}
		if (tail) {
			Clip *next = scene->getTailClip(c2, track);
			next->setTransition(new Transition(tail));
		}
		ClipViewItem *cv1 = new ClipViewItem( c1, currentZoom );
		cv1->setParentItem( tracks.at( track ) );
		updateTransitions( cv1, false );
		ClipViewItem *cv2 = new ClipViewItem( c2, currentZoom );
		cv2->setParentItem( tracks.at( track ) );
		updateTransitions( cv2, false );
		itemSelected(cv2);
		clipThumbRequest( cv1, true );
		clipThumbRequest( cv1, false );
		clipThumbRequest( cv2, true );
		clipThumbRequest( cv2, false );
	}
	else {
		ClipViewItem *cv1 = getClipViewItem(c1, track);
		updateTransitions( cv1, true );
		removeItem(cv1);
		delete cv1;
		ClipViewItem *cv2 = getClipViewItem(c2, track);
		updateTransitions( cv2, true );
		removeItem(cv2);
		delete cv2;
		updateStabilize(c1, NULL, true);
		scene->removeClip(c1);
		updateStabilize(c2, NULL, true);
		scene->removeClip(c2);
		updateStabilize(c, NULL, false);
		scene->addClip(c, track);
		if (trans) {
			c->setTransition(new Transition(trans));
		}
		if (tail) {
			Clip *next = scene->getTailClip(c, track);
			next->setTransition(new Transition(tail));
		}
		ClipViewItem *cv = new ClipViewItem( c, currentZoom );
		cv->setParentItem( tracks.at( track ) );
		updateTransitions( cv, false );
		itemSelected(cv);
		clipThumbRequest( cv, true );
		clipThumbRequest( cv, false );
	}
	updateAfterEdit(true, false);
}



void Timeline::commandEffectAddRemove(QList<Clip*> clips, QList<int> ltracks, QList< QSharedPointer<Filter> > filters, bool isVideo, QList<int> indexes, bool remove)
{
	if (remove) {
		for (int i = 0; i < clips.count(); ++i) {
			Clip *c = clips.at(i);
			QSharedPointer<Filter> f = filters.at(i);
			
			updateStabilize(c, f.data(), true);
			if (isVideo) {
				c->videoFilters.remove( f.staticCast<GLFilter>() );
			}
			else
				c->audioFilters.remove( f.staticCast<AudioFilter>() );
		}
	}
	else {
		for (int i = 0; i < clips.count(); ++i) {
			Clip *c = clips.at(i);
			QSharedPointer<Filter> f = filters.at(i);
			int index = indexes.at(i);
		
			if (isVideo) {
				if ( index == -1 )
					c->videoFilters.append( f.staticCast<GLFilter>() );
				else
					c->videoFilters.insert( index, f.staticCast<GLFilter>() );
			}
			else {
				if ( index == -1 )
					c->audioFilters.append( f.staticCast<AudioFilter>() );
				else
					c->audioFilters.insert( index, f.staticCast<AudioFilter>() );
			}
			updateStabilize(c, f.data(), false);
		}
	}

	// each clip once: selecting it again would unselect it
	QList<AbstractViewItem*> views;
	for (int i = 0; i < clips.count(); ++i) {
		AbstractViewItem *view = getClipViewItem(clips.at(i), ltracks.at(i));
		if ( !views.contains( view ) )
			views.append( view );
	}
	for (int i = 0; i < views.count(); ++i) {
		itemSelected(views.at(i), i > 0, i < views.count() - 1);
	}
	updateAfterEdit(true, false);
}



void Timeline::commandTrackAddRemove(int index, bool remove, bool noparent)
{
	if ( !noparent ) // special for setScene() that doesn't set a undo command and has already the track
		topParent->timelineTrackAddRemove(index, remove);

	// the active track stays the same one, or becomes the one which takes its place
	int active = cursor->getActiveTrack();
	if ( remove && index < active )
		--active;
	else if ( !remove && index <= active )
		++active;

	if (remove) {
		QGraphicsItem *it = tracks.takeAt( index );
		removeItem( it );
		delete it;
		for ( int i = 0; i < tracks.count(); ++i )
			tracks.at( tracks.count() - 1 - i )->setPos( 0, ((trackHeight() + 1) * i) + RULERHEIGHT );
	}
	else {
		TrackViewItem *tv = new TrackViewItem();
		tracks.insert( index, tv );
		addItem( tv );
		int i;
		for ( i = 0; i < tracks.count(); ++i )
			tracks.at( tracks.count() - 1 - i )->setPos( 0, ((trackHeight() + 1) * i) + RULERHEIGHT );
	}
	
	cursor->setHeight( (tracks.count() * (trackHeight() + 1)) + RULERHEIGHT );
	cursor->setActiveTrack( qMin( active, tracks.count() - 1 ) );
	updateAfterEdit(false, true);
}



void Timeline::commandEffectMove(Clip *c, double newPos, bool isVideo, int index)
{
	scene->effectMove( c, newPos, isVideo, index );
	if (effectItem) {
		effectItem->setPosition(newPos);
	}

	updateAfterEdit(true, false);
}



void Timeline::commandEffectResize(Clip *c, bool resizeStart, double offset, double position, double length, bool video, int effectIndex)
{
	if (resizeStart) {
		scene->effectResizeStart( c, position + offset, length, video, effectIndex );
	}
	else {
		scene->effectResize( c, length, video, effectIndex );
	}

	if (effectItem) {
		effectItem->setGeometry(position + offset, length);
	}

	updateAfterEdit(true, false);
}



void Timeline::commandEffectBypass(Clip *c, const QList< QSharedPointer<Filter> > &filters, bool bypass)
{
	foreach ( QSharedPointer<Filter> f, filters )
		f->setBypassed( bypass );

	ClipViewItem *cv = getClipViewItem( c, -1 );
	if ( cv ) {
		// the waveform follows the volume
		cv->update();
		itemSelected( cv );
	}
	updateAfterEdit(true, false);
}



QList<Clip*> Timeline::selectedClips()
{
	QList<Clip*> list;
	foreach ( AbstractViewItem *av, selectedItems ) {
		if ( av->data( DATAITEMTYPE ).toInt() == TYPECLIP )
			list.append( ((ClipViewItem*)av)->getClip() );
	}
	return list;
}



bool Timeline::trackMuted( int track, bool video ) const
{
	if ( track < 0 || track >= scene->tracks.count() )
		return false;
	return video ? scene->tracks.at( track )->videoMuted() : scene->tracks.at( track )->audioMuted();
}



bool Timeline::clipMuted( Clip *c, bool video ) const
{
	if ( video ? c->videoMuted() : c->audioMuted() )
		return true;
	foreach ( Track *t, scene->tracks ) {
		if ( t->indexOf( c ) >= 0 )
			return video ? t->videoMuted() : t->audioMuted();
	}
	return false;
}



void Timeline::muteClips( const QList<Clip*> &clips, bool video, bool mute )
{
	QList<Clip*> changed;
	foreach ( Clip *c, clips ) {
		if ( (video ? c->videoMuted() : c->audioMuted()) != mute )
			changed.append( c );
	}
	if ( !changed.isEmpty() )
		undoStack->push( new UndoClipMute( this, changed, video, mute ) );
}



void Timeline::muteTrack( int track, bool video, bool mute )
{
	if ( track >= 0 && track < scene->tracks.count() && trackMuted( track, video ) != mute )
		undoStack->push( new UndoTrackMute( this, track, video, mute ) );
}



void Timeline::toggleMute( bool video )
{
	QList<Clip*> clips = selectedClips();
	if ( clips.isEmpty() ) {
		int track = activeTrack();
		muteTrack( track, video, !trackMuted( track, video ) );
		return;
	}
	bool allCut = true;
	foreach ( Clip *c, clips )
		allCut = allCut && (video ? c->videoMuted() : c->audioMuted());
	muteClips( clips, video, !allCut );
}



void Timeline::commandClipMute( const QList<Clip*> &clips, bool video, bool mute )
{
	{
		QMutexLocker ml( &scene->mutex );
		foreach ( Clip *c, clips ) {
			if ( video )
				c->setVideoMuted( mute );
			else
				c->setAudioMuted( mute );
		}
		scene->changed();
	}
	foreach ( Clip *c, clips ) {
		ClipViewItem *cv = getClipViewItem( c, -1 );
		if ( cv )
			cv->update();
	}
	updateAfterEdit( true, false );
}



void Timeline::commandTrackMute( int track, bool video, bool mute )
{
	if ( track < 0 || track >= scene->tracks.count() )
		return;
	{
		QMutexLocker ml( &scene->mutex );
		if ( video )
			scene->tracks.at( track )->setVideoMuted( mute );
		else
			scene->tracks.at( track )->setAudioMuted( mute );
		scene->changed();
	}
	// the margin and the clips
	emit tracksShownChanged();
	update();
	updateAfterEdit( true, false );
}



void Timeline::commandEffectReorder(Clip *c, int track, int oldIndex, int newIndex, bool isVideo)
{
	ClipViewItem *cv = getClipViewItem(c, track);
	if (isVideo) {
		c->videoFilters.move(oldIndex, newIndex);
	}
	else {
		c->audioFilters.move(oldIndex, newIndex);
	}
	
	itemSelected(cv);
	updateAfterEdit(true, false);
}



QList<Clip*> Timeline::selectedTransitionClips()
{
	QList<Clip*> list;
	foreach ( Clip *c, selectedClips() ) {
		if ( c->getTransition() )
			list.append( c );
	}
	return list;
}



QList< QSharedPointer<Filter> > Timeline::filtersSharingSettings( QSharedPointer<Filter> f )
{
	QList< QSharedPointer<Filter> > list;
	list << f;
	QList<Clip*> clips = selectedClips();
	if ( clips.count() < 2 )
		return list;
	// which clip it belongs to, and as what
	enum Kind { NONE, TRANSITIONVIDEO, TRANSITIONAUDIO, EFFECTVIDEO, EFFECTAUDIO } kind = NONE;
	Clip *owner = NULL;
	int occurrence = 0;
	foreach ( Clip *c, clips ) {
		Transition *t = c->getTransition();
		if ( t && t->getVideoFilter().data() == f.data() )
			kind = TRANSITIONVIDEO;
		else if ( t && t->getAudioFilter().data() == f.data() )
			kind = TRANSITIONAUDIO;
		else {
			// the n-th effect of this type of the clip
			int n = 0;
			for ( int k = 0; k < c->videoFilters.count() && kind == NONE; ++k ) {
				if ( c->videoFilters.at( k ).data() == f.data() ) {
					kind = EFFECTVIDEO;
					occurrence = n;
				}
				else if ( c->videoFilters.at( k )->getIdentifier() == f->getIdentifier() )
					++n;
			}
			n = 0;
			for ( int k = 0; k < c->audioFilters.count() && kind == NONE; ++k ) {
				if ( c->audioFilters.at( k ).data() == f.data() ) {
					kind = EFFECTAUDIO;
					occurrence = n;
				}
				else if ( c->audioFilters.at( k )->getIdentifier() == f->getIdentifier() )
					++n;
			}
		}
		if ( kind != NONE ) {
			owner = c;
			break;
		}
	}
	if ( !owner )
		return list;
	foreach ( Clip *c, clips ) {
		if ( c == owner )
			continue;
		QSharedPointer<Filter> other;
		if ( kind == TRANSITIONVIDEO && c->getTransition() )
			other = c->getTransition()->getVideoFilter();
		else if ( kind == TRANSITIONAUDIO && c->getTransition() )
			other = c->getTransition()->getAudioFilter();
		else if ( kind == EFFECTVIDEO || kind == EFFECTAUDIO ) {
			int n = 0;
			if ( kind == EFFECTVIDEO ) {
				for ( int k = 0; k < c->videoFilters.count() && other.isNull(); ++k ) {
					if ( c->videoFilters.at( k )->getIdentifier() == f->getIdentifier() && n++ == occurrence )
						other = c->videoFilters.at( k );
				}
			}
			else {
				for ( int k = 0; k < c->audioFilters.count() && other.isNull(); ++k ) {
					if ( c->audioFilters.at( k )->getIdentifier() == f->getIdentifier() && n++ == occurrence )
						other = c->audioFilters.at( k );
				}
			}
		}
		if ( !other.isNull() && other.data() != f.data() && other->getIdentifier() == f->getIdentifier() )
			list << other;
	}
	return list;
}



void Timeline::paramUndoCommand(QSharedPointer<Filter> f, Parameter *p, QVariant oldValue, QVariant newValue)
{
	// The setting of a transition or of an effect of a clip which is selected with others: the same setting of the same one of the others
	QList< QSharedPointer<Filter> > filters = filtersSharingSettings( f );
	bool simple = p->type != Parameter::PSHADEREDIT && p->type != Parameter::PSTATUS && p->type != Parameter::PANALYSIS;
	if ( filters.count() > 1 && simple && p->graph.keys.isEmpty() ) {
		QList<UndoEffectParams::Change> changes;
		UndoEffectParams::Change first = { f, p, oldValue, newValue };
		changes.append( first );
		foreach ( QSharedPointer<Filter> other, filters ) {
			if ( other.data() == f.data() )
				continue;
			foreach ( Parameter *q, other->getParameters() ) {
				if ( q->id != p->id || q->type != p->type || !q->graph.keys.isEmpty() || q->value == newValue )
					continue;
				UndoEffectParams::Change change = { other, q, q->value, newValue };
				changes.append( change );
				// as for the first one, the value is set when the command is made
				q->value = newValue;
			}
		}
		if ( changes.count() > 1 ) {
			undoStack->push( new UndoEffectParams( this, changes ) );
			updateAfterEdit( true, false );
			return;
		}
	}
	UndoEffectParam *u = new UndoEffectParam(this, f, p, oldValue, newValue);
	undoStack->push(u);
}



void Timeline::ovdDragStarted(QSharedPointer<GLFilter> f)
{
	commitOvdDrag();
	// only for the effects of the clips: a demonstration is not part of the history
	bool ofClip = false;
	foreach ( Track *track, scene->tracks ) {
		for ( int i = 0; i < track->clipCount() && !ofClip; ++i ) {
			Clip *c = track->clipAt( i );
			for ( int k = 0; k < c->videoFilters.count() && !ofClip; ++k )
				ofClip = c->videoFilters.at( k ).data() == f.data();
		}
	}
	if ( !ofClip )
		return;
	foreach ( Parameter *p, f->getParameters() ) {
		// the animated ones have their own steps
		if ( p->graph.keys.isEmpty() ) {
			OvdSetting setting = { f.staticCast<Filter>(), p, p->value };
			ovdSettings.append( setting );
		}
	}
}



void Timeline::ovdDragFinished()
{
	if ( !ovdSettings.isEmpty() )
		ovdTimer.start();
}



void Timeline::commitOvdDrag()
{
	ovdTimer.stop();
	QList<UndoEffectParams::Change> changes;
	foreach ( const OvdSetting &s, ovdSettings ) {
		if ( s.param->value != s.value ) {
			UndoEffectParams::Change change = { s.filter, s.param, s.value, s.param->value };
			changes.append( change );
		}
	}
	ovdSettings.clear();
	if ( changes.isEmpty() )
		return;
	undoStack->push( new UndoEffectParams( this, changes, QObject::tr("%1: change on the picture").arg( changes.first().filter->getFilterName() ) ) );
	updateAfterEdit( false, false );
}



void Timeline::commandEffectParam(QSharedPointer<Filter> filter, Parameter *param, QVariant value)
{
	param->value = value;
	// the widgets are made again, the selection stays: it can be of several clips
	if ( effectItem ) {
		removeItem( effectItem );
		delete effectItem;
		effectItem = NULL;
	}
	emit clipSelected( getSelectedClip() );
	if ( param->type == Parameter::PSHADEREDIT ) {
		GLCustom *f = (GLCustom*) filter.data();
		f->setCustomParams( value.toString() );
	}
	
	updateAfterEdit(true, false);
}



void Timeline::animUndoCommand(QSharedPointer<Filter> f, QList<AnimationChange> changes, bool mergeable)
{
	UndoEffectAnim *u = new UndoEffectAnim(this, f, changes, mergeable);
	undoStack->push(u);
}



void Timeline::commandEffectAnim(QSharedPointer<Filter> filter, const QList<AnimationChange> &changes, bool useNewKeys)
{
	Q_UNUSED( filter );

	QList<Parameter*> params;
	for ( int i = 0; i < changes.count(); ++i ) {
		changes[i].param->graph.keys = useNewKeys ? changes[i].newKeys : changes[i].oldKeys;
		params.append( changes[i].param );
	}
	// the animation editor reloads the keys in place if it shows one of these parameters, else the effect widgets are refreshed
	emit animGraphRestored( params );
	updateAfterEdit(true, false);
}



void Timeline::transitionChanged(Clip *clip, QString filterName, bool isVideo)
{
	QSharedPointer<Filter> f;
	if (isVideo) {
		f = clip->getTransition()->getVideoFilter();
	}
	else {
		f = clip->getTransition()->getAudioFilter();
	}
	UndoTransitionChanged *u = new UndoTransitionChanged(this, clip, f, filterName, isVideo);
	undoStack->push(u);
}



void Timeline::selectionTransitionChanged( Clip *clip, QString filterName, bool isVideo )
{
	QList<Clip*> targets = selectedTransitionClips();
	if ( !targets.contains( clip ) )
		targets = QList<Clip*>() << clip;
	if ( targets.count() == 1 ) {
		transitionChanged( clip, filterName, isVideo );
		return;
	}
	undoStack->beginMacro( tr("Change the transitions") );
	foreach ( Clip *c, targets ) {
		QSharedPointer<Filter> now = isVideo ? c->getTransition()->getVideoFilter().staticCast<Filter>()
			: c->getTransition()->getAudioFilter().staticCast<Filter>();
		if ( !now.isNull() && now->getFilterName() == filterName )
			continue;
		transitionChanged( c, filterName, isVideo );
	}
	undoStack->endMacro();
}



void Timeline::commandTransitionChanged(Clip *clip, QSharedPointer<Filter> oldFilter, QString newFilter, bool isVideo, bool undo)
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	
	if ( undo ) {
		if (isVideo) {
			clip->getTransition()->setVideoFilter( oldFilter.staticCast<GLFilter>() );
		}
		else {
			clip->getTransition()->setAudioFilter( oldFilter.staticCast<AudioFilter>() );
		}
	}
	else {
		if (isVideo) {
			for ( int i = 0; i < fc->videoTransitions.count(); ++i ) {
				if ( fc->videoTransitions[ i ].name == newFilter ) {
					QSharedPointer<Filter> f = fc->videoTransitions[ i ].create();
					clip->getTransition()->setVideoFilter( f.staticCast<GLFilter>() );
					break;
				}
			}
		}
		else {
			for ( int i = 0; i < fc->audioTransitions.count(); ++i ) {
				if ( fc->audioTransitions[ i ].name == newFilter ) {
					QSharedPointer<Filter> f = fc->audioTransitions[ i ].create();
					clip->getTransition()->setAudioFilter( f.staticCast<AudioFilter>() );
					break;
				}
			}
		}
	}
	
	ClipViewItem *selected = getSelectedClip();
	if ( selected ) {
		emit clipSelected( selected );
	}
	updateAfterEdit(true, false);
}



// the clips of a track, in the order of their positions
static QList<Clip*> clipsOfTrack( TrackViewItem *track )
{
	QMap<double, Clip*> map;
	foreach ( QGraphicsItem *it, track->childItems() ) {
		if ( it->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			Clip *c = ((ClipViewItem*)it)->getClip();
			map.insert( c->position(), c );
		}
	}
	return map.values();
}



bool Timeline::cutAfter( ClipViewItem *clip, Cut &cut )
{
	int track = getTrack( clip->sceneBoundingRect().topLeft() );
	if ( track < 0 )
		return false;
	QList<Clip*> clips = clipsOfTrack( tracks[track] );
	int i = clips.indexOf( clip->getClip() );
	if ( i < 0 || i + 1 >= clips.count() )
		return false;
	double margin = scene->getProfile().getVideoFrameDuration() / 4.0;
	Clip *a = clips[i], *b = clips[i + 1];
	// a gap between them: no cut
	if ( b->position() > a->position() + a->length() + margin )
		return false;
	cut.a = a;
	cut.b = b;
	cut.track = track;
	return true;
}



bool Timeline::cutBefore( ClipViewItem *clip, Cut &cut )
{
	int track = getTrack( clip->sceneBoundingRect().topLeft() );
	if ( track < 0 )
		return false;
	QList<Clip*> clips = clipsOfTrack( tracks[track] );
	int i = clips.indexOf( clip->getClip() );
	if ( i < 1 )
		return false;
	ClipViewItem *previous = getClipViewItem( clips[i - 1], track );
	return previous && cutAfter( previous, cut );
}



QList<Timeline::Cut> Timeline::cutsToJoin()
{
	QList<Cut> cuts;
	QList<Clip*> selected;
	QList<ClipViewItem*> views;
	foreach ( AbstractViewItem *av, selectedItems ) {
		if ( av->data( DATAITEMTYPE ).toInt() == TYPECLIP ) {
			views.append( (ClipViewItem*)av );
			selected.append( ((ClipViewItem*)av)->getClip() );
		}
	}
	if ( views.count() >= 2 ) {
		foreach ( ClipViewItem *cv, views ) {
			Cut cut;
			if ( cutAfter( cv, cut ) && selected.contains( cut.b ) )
				cuts.append( cut );
		}
		return cuts;
	}
	// at the playhead, on all the tracks: on the cut, or inside the transition which is there
	double frame = scene->getProfile().getVideoFrameDuration();
	double pts = playheadFrame();
	for ( int t = 0; t < tracks.count(); ++t ) {
		foreach ( Clip *c, clipsOfTrack( tracks[t] ) ) {
			ClipViewItem *cv = getClipViewItem( c, t );
			Cut cut;
			if ( !cv || !cutAfter( cv, cut ) )
				continue;
			double from = cut.b->position(), to = qMax( cut.a->position() + cut.a->length(), from );
			if ( pts >= from - frame / 2 && pts <= to + frame / 2 )
				cuts.append( cut );
		}
	}
	return cuts;
}



int Timeline::addTransitions( const QList<Cut> &cuts, double length, const QString &video, const QString &audio, QString &problem, bool overlap, bool allTracks )
{
	const double frame = scene->getProfile().getVideoFrameDuration();
	// an overlap of 2 frames at least is a transition
	const double least = 2 * frame;
	const double wanted = qMax( least, nearestPTS( length, frame ) );
	problem.clear();

	// How far the end of a and the start of b can move, signed: more when it makes the transition longer. Each side gets
	// shorter by frames, until what the neighbors say is allowed.
	auto fitB = [&]( Clip *b, int track, double db ) {
		double endB = b->position() + b->length();
		while ( qAbs( db ) > frame / 4 ) {
			double np = b->position() - db;
			if ( scene->canResizeStart( b, np, endB, track ) )
				return db;
			db += db > 0 ? -frame : frame;
		}
		return 0.0;
	};
	auto fitA = [&]( Clip *a, int track, double da ) {
		while ( qAbs( da ) > frame / 4 ) {
			double nl = a->length() + da;
			if ( scene->canResize( a, nl, track ) )
				return da;
			da += da > 0 ? -frame : frame;
		}
		return 0.0;
	};

	// what each cut can have, before anything is changed
	struct Plan { Cut cut; double da, db, shift; };
	QList<Plan> plans;
	bool shortened = false;
	foreach ( const Cut &cut, cuts ) {
		Clip *a = cut.a, *b = cut.b;
		Plan plan;
		plan.cut = cut;
		plan.da = plan.db = plan.shift = 0;
		// the transition is there already: its length changes, around the same middle
		double current = b->getTransition() ? b->getTransition()->length() : 0;
		double delta = wanted - current;
		if ( overlap ) {
			// the overlap cannot be longer than what the two clips have of their own, apart from their other transitions
			Transition *tail = scene->getTailTransition( b, cut.track );
			double room = qMin( a->length() - ( a->getTransition() && a->getTransition() != b->getTransition() ? a->getTransition()->length() : 0 ),
				b->length() - ( tail ? tail->length() : 0 ) ) - frame;
			double target = qMin( wanted, floor( qMax( room, 0.0 ) / frame ) * frame );
			if ( target < least - frame / 4 ) {
				problem = tr("The clips are too short for a transition of that length.");
				continue;
			}
			if ( target < wanted - frame / 4 )
				shortened = true;
			delta = target - current;
			plan.shift = qAbs( delta ) >= frame / 2 ? -delta : 0;
			if ( plan.shift != 0 ) {
				double np = b->position() + plan.shift, wantedPos = np;
				bool can = allTracks ? scene->canMoveAllTracks( b, cut.track, np ) : scene->canMoveMulti( b, b->length(), np, cut.track );
				// the clips of the other tracks cannot go as far: the overlap would not be the one asked
				if ( !can || qAbs( np - wantedPos ) > frame / 4 ) {
					problem = allTracks ? tr("The clips of the other tracks cannot be moved earlier by as much.") : tr("The clips which follow cannot be moved earlier here.");
					continue;
				}
			}
		}
		else if ( delta >= frame / 2 ) {
			// longer: the media beyond the cut, on each side
			double handleA = qMax( 0.0, scene->maxLength( a, false ) - a->length() );
			double handleB = qMax( 0.0, scene->maxLength( b, true ) - b->length() );
			double da = qMin( handleA, delta / 2 );
			double db = qMin( handleB, delta - da );
			da = qMin( handleA, delta - db );
			da = floor( da / frame ) * frame;
			db = floor( db / frame ) * frame;
			da = fitA( a, cut.track, da );
			db = fitB( b, cut.track, db );
			if ( current == 0 && da + db < least - frame / 4 ) {
				problem = da + db <= 0 ? tr("The clips have no more media than what they show: there is nothing to make a transition with.")
					: tr("Not enough media beyond the cut for a transition.");
				continue;
			}
			if ( da + db < delta - frame / 4 )
				shortened = true;
			plan.da = da;
			plan.db = db;
		}
		else if ( current > 0 && delta <= -frame / 2 ) {
			// shorter: each clip gives back half of what it has beyond the cut
			double need = qMin( -delta, current - least );
			double sa = floor( need / 2 / frame ) * frame;
			double sb = floor( ( need - sa ) / frame ) * frame;
			plan.da = fitA( a, cut.track, -sa );
			plan.db = fitB( b, cut.track, -sb );
		}
		plans.append( plan );
	}
	if ( plans.isEmpty() )
		return 0;

	// the step of the history is opened by the first change: when nothing is changed (what is asked is already so), none is left
	int made = 0;
	bool opened = false;
	auto open = [&]() {
		if ( !opened ) {
			undoStack->beginMacro( plans.count() > 1 ? tr("Add transitions") : tr("Add a transition") );
			opened = true;
		}
	};
	foreach ( const Plan &plan, plans ) {
		Clip *a = plan.cut.a, *b = plan.cut.b;
		ClipViewItem *cva = getClipViewItem( a, plan.cut.track ), *cvb = getClipViewItem( b, plan.cut.track );
		if ( !cva || !cvb )
			continue;
		bool changed = false;
		if ( plan.shift != 0 ) {
			// b and what follows it on the track move together: the overlap is made, or changed, by the move
			double np = b->position() + plan.shift;
			if ( allTracks ? scene->canMoveAllTracks( b, plan.cut.track, np ) : scene->canMoveMulti( b, b->length(), np, plan.cut.track ) ) {
				open();
				// the first clip of each track from the start of b, or only b and what follows it on its track
				QList<Clip*> firsts;
				if ( allTracks )
					firsts = scene->firstClipsFrom( b->position() );
				else {
					for ( int t = 0; t < scene->tracks.count(); ++t )
						firsts.append( t == plan.cut.track ? b : NULL );
				}
				double delta = np - b->position();
				for ( int t = 0; t < firsts.count(); ++t ) {
					Clip *c = firsts[t];
					if ( !c )
						continue;
					double oldPos = c->position();
					Transition *oldTrans = c->getTransition() ? new Transition( c->getTransition() ) : NULL;
					scene->moveMulti( c, t, oldPos + delta );
					undoStack->push( new UndoClipMove( this, c, true, t, t, oldPos, c->position(), oldTrans, c->getTransition(), NULL, NULL, true ) );
					delete oldTrans;
					Track *track = scene->tracks.at( t );
					for ( int i = track->indexOf( c ); i >= 0 && i < track->clipCount(); ++i )
						syncClipView( track->clipAt( i ), t );
				}
				updateAfterEdit( true, true );
				changed = true;
			}
		}
		if ( plan.db != 0 || plan.da != 0 ) {
			// the first side changed what is around: each side is checked again, it can refuse now, then the other one alone makes it
			double db = fitB( b, plan.cut.track, plan.db );
			if ( db != 0 ) {
				open();
				double endB = b->position() + b->length();
				double np = b->position() - db;
				updateTransitions( cvb, true );
				cvb->setGeometry( np, endB - np );
				updateTransitions( cvb, false );
				clipItemResized( cvb, 1 );
				changed = true;
			}
			double da = fitA( a, plan.cut.track, plan.da );
			if ( da != 0 ) {
				open();
				updateTransitions( cva, true );
				cva->setLength( a->length() + da );
				updateTransitions( cva, false );
				clipItemResized( cva, 2 );
				changed = true;
			}
		}
		if ( !b->getTransition() ) {
			problem = tr("The transition could not be made here.");
			continue;
		}
		// the types: the new one is made of the first of the lists
		QSharedPointer<GLFilter> vf = b->getTransition()->getVideoFilter();
		QSharedPointer<AudioFilter> af = b->getTransition()->getAudioFilter();
		if ( !video.isEmpty() && ( vf.isNull() || vf->getFilterName() != video ) ) {
			open();
			transitionChanged( b, video, true );
			changed = true;
		}
		if ( !audio.isEmpty() && ( af.isNull() || af->getFilterName() != audio ) ) {
			open();
			transitionChanged( b, audio, false );
			changed = true;
		}
		// counted when it is made or changed, not when it was already as asked
		if ( changed )
			++made;
	}
	if ( opened )
		undoStack->endMacro();
	if ( shortened && problem.isEmpty() )
		problem = tr("Shortened to what the media beyond the cuts allows.");
	return made;
}



void Timeline::addTransition()
{
	addTransitionAt( cutsToJoin() );
}



void Timeline::addTransitionAt( const QList<Cut> &cuts )
{
	if ( cuts.isEmpty() ) {
		topParent->showStatus( tr("No cut to join: put the playhead on a cut between two clips, or select clips which follow each other.") );
		return;
	}
	AddTransitionDialog dialog( topParent, cuts.count() );
	// one which is there already gives its types and its length
	foreach ( const Cut &cut, cuts ) {
		Transition *t = cut.b->getTransition();
		if ( t ) {
			dialog.setCurrent( t->getVideoFilter() ? t->getVideoFilter()->getFilterName() : QString(),
				t->getAudioFilter() ? t->getAudioFilter()->getFilterName() : QString(), t->length() / MICROSECOND );
			break;
		}
	}
	if ( dialog.exec() != QDialog::Accepted )
		return;
	QString problem;
	int made = addTransitions( cuts, dialog.length(), dialog.videoName(), dialog.audioName(), problem, dialog.overlap(), dialog.allTracks() );
	QString done = tr("%n transition(s) set", "", made);
	if ( made )
		topParent->showInfo( problem.isEmpty() ? done : done + " - " + problem );
	else if ( problem.isEmpty() )
		topParent->showInfo( tr("The transition is already as asked.") );
	else
		topParent->showStatus( problem );
}
