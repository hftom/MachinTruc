#include <math.h>
#include <algorithm>

#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QAbstractSpinBox>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QGraphicsSceneWheelEvent>
#include <QPainter>
#include <QtMath>
#include <QDebug>

#include "../selectionrect.h"
#include "gui/hintbar.h"
#include "engine/util.h"

#include "animitem.h"

#define BORDER 12 // above the graph: the scroll bar is there
#define BOTTOMBORDER 5
#define SCROLLBARH 7 // height of the scroll bar (while zoomed), at the top of the view
#define SCROLLHIT 10 // the clicks above this are for the scroll bar
#define MAXFRAMEWIDTH 24.0 // pixels of a frame at the maximum zoom
#define CURSORMARGIN 20 // pixels from the edges of the view where the cursor makes it scroll
#define SNAPCURSOR 8 // pixels from the cursor where a key dragged in time snaps to it
#define DRAGSETTLE 250 // ms after a drag where the positions coming from the video are ignored
#define SNAPKEY 5 // pixels from a key where the cursor snaps to it



AnimItem::AnimItem() : QGraphicsRectItem(),
	currentParamWidget( NULL ),
	currentFilterWidget( NULL ),
	lastPts( 0 ),
	timeDragged( false ),
	dragIndex( -1 ),
	draggedKey( NULL ),
	draggingKey( false ),
	frameDuration( 40000 ),
	draggingCursor( false ),
	height( 10 ),
	viewWidth( 10 ),
	zoom( 1 ),
	draggingBar( false ),
	barGrab( 0 ),
	scrollX( 0 ),
	groupDrag( false ),
	rubberBanding( false ),
	rubberAdd( false ),
	cursorPos( -1 )
{
	// the gestures are told in the status bar
	setAcceptHoverEvents( true );
	setRect( 0, 0, 10, 10 );
	setPen( QPen( QColor("silver") ) );
	setBrush( QBrush( QColor(255,255,200) ) );

	reset();
}



void AnimItem::reset()
{
	if ( currentFilterWidget )
		currentFilterWidget->setAnimActive( NULL );

	if ( currentParamWidget )
		disconnect( currentParamWidget, SIGNAL(keyValueChanged(Parameter*,QVariant)), this, SLOT(keyValueChanged(Parameter*,QVariant)) );

	currentParam = NULL;
	currentParamWidget = NULL;
	currentFilterWidget = NULL;
	currentKeyIndex = 0;
	draggingCursor = false;
	timeDragged = false;
	draggingKey = false;
	draggedKey = NULL;
	groupDrag = false;
	rubberBanding = false;
	marked.clear();
	dragBase.clear();
	qApp->removeEventFilter( this );
	cursorPos = -1;
	ghostParams.clear();
	ghostColors.clear();
	committed.clear();
	notifyKeyType( -1 );
}



void AnimItem::setCursorPos( double pts, bool isPlaying )
{
	Q_UNUSED( isPlaying );

	if ( draggingKey || draggingCursor || ( dragEnd.isValid() && dragEnd.elapsed() < DRAGSETTLE ) )
		return;

	lastPts = pts;
	updateCursor();
}



void AnimItem::updateCursor()
{
	double pos = -1;
	if ( currentParam && currentFilterWidget ) {
		QSharedPointer<Filter> f = currentFilterWidget->getFilter();
		if ( f && f->getLength() > 0 )
			pos = ptsToTime( f, lastPts );
	}

	if ( qAbs( pos - cursorPos ) > 0.00001 ) {
		cursorPos = pos;
		ensureCursorVisible();
		syncSelection();
		update();
	}
}



// The key at the cursor (within a frame), the nearest one. Created if there is none and create is set:
// the cursor decides which time of the animation is edited. -1 if the cursor is outside of the effect.
int AnimItem::keyAtCursor( bool create )
{
	if ( !currentParam || !currentFilterWidget || cursorPos < 0 || cursorPos > 1 )
		return -1;
	QSharedPointer<Filter> f = currentFilterWidget->getFilter();
	if ( !f || f->getLength() <= 0 )
		return -1;

	double best = frameDuration * 1.001 / qMax( animSpan( f ), frameDuration ); // a frame
	int index = -1;
	for ( int i = 0; i < currentParam->graph.keys.count(); ++i ) {
		double d = qAbs( currentParam->graph.keys[i].x - cursorPos );
		if ( d <= best ) {
			best = d;
			index = i;
		}
	}
	if ( index < 0 && create ) {
		index = createKeyAt( cursorPos );
		selectIndex( index );
	}
	return index;
}



// A key at this time on the edited parameter and on the synchronized ones, at the value of their curves.
int AnimItem::createKeyAt( double x )
{
	QList<AnimationKey> &gk = currentParam->graph.keys;
	int pos = 0;
	while ( pos < gk.count() && gk[pos].x <= x )
		++pos;
	pos = qBound( 1, pos, gk.count() - 1 );

	double y = currentParam->graph.valueAt( x );
	gk.insert( pos, AnimationKey( AnimationKey::LINEAR, x, y ) );

	KeyItem *k = new KeyItem( this );
	k->setKeyType( AnimationKey::LINEAR );
	k->setPos( timeToX( x ) - HALFKEYSIZE, rect().height() - y * rect().height() - HALFKEYSIZE + BORDER );
	keys.insert( pos, k );
	// the keys marked after the new one have the next index: the marks are of the keys, not of the places
	QSet<int> shifted;
	foreach ( int j, marked )
		shifted.insert( j >= pos ? j + 1 : j );
	setMarks( shifted );

	insertSyncedKeys( x );
	return pos;
}



void AnimItem::selectIndex( int index )
{
	for ( int i = 0; i < keys.count(); ++i )
		keys[i]->setSelected( i == index );
	currentKeyIndex = index;
	notifyKeyType( index );
	update();
}



// The selected key is the one at the cursor, if any. The widget of the parameter shows the value at the cursor.
void AnimItem::syncSelection()
{
	if ( !currentParam || keys.isEmpty() )
		return;

	int index = keyAtCursor( false );
	for ( int i = 0; i < keys.count(); ++i )
		keys[i]->setSelected( i == index );
	if ( index >= 0 )
		currentKeyIndex = index;
	notifyKeyType( index );

	if ( currentParamWidget && cursorPos >= 0 && cursorPos <= 1 && !currentParam->graph.keys.isEmpty() )
		currentParamWidget->animValueChanged( currentParam->getUnnormalizedValue( currentParam->graph.valueAt( cursorPos ) ) );
	update();
}



// The value is in the units of the parameter and stays within its range.
void AnimItem::setKeyValue( int index, double value )
{
	currentParam->graph.keys[index].y = qBound( 0.0, currentParam->getNormalizedKeyValue( value ), 1.0 );
	double h = rect().height();
	keys[index]->setPos( timeToX( currentParam->graph.keys[index].x ) - HALFKEYSIZE,
			h - currentParam->graph.keys[index].y * h - HALFKEYSIZE + BORDER );
	propagateConstant( index );
	currentKeyIndex = index;
}



// The time of the animations goes from the first frame of the effect (0) to its last frame (1), a frame before its end:
// the effect isn't active at its end, and the keys at 0 and 1 are the values shown on the first and last frames.
// The duration from the first to the last frame, 0 for an effect of one frame.
double AnimItem::animSpan( QSharedPointer<Filter> f )
{
	return qMax( 0.0, f->getLength() - frameDuration );
}



// The frame which is shown at a time: the same alignment as the seeks of the editor (and of the timeline).
double AnimItem::alignPts( double pts )
{
	if ( frameDuration <= 0 )
		return pts;
	return floor( pts / frameDuration + 1e-6 ) * frameDuration;
}



double AnimItem::ptsToTime( QSharedPointer<Filter> f, double pts )
{
	// the position of the playhead is given within a fraction of a frame (the timeline puts it a quarter of a frame
	// after the edges): the cursor is on the frame which is shown
	pts = alignPts( pts );
	double start = f->getPosition() + f->getPositionOffset();
	double span = animSpan( f );
	if ( span <= 0 )
		return ( pts >= start && pts < start + f->getLength() ) ? 0 : -1;
	return ( pts - start ) / span;
}



double AnimItem::timeToPts( QSharedPointer<Filter> f, double x )
{
	return f->getPosition() + f->getPositionOffset() + x * animSpan( f );
}



// Selecting a key puts the cursor, and so the video, at its time.
void AnimItem::seekToKey( KeyItem *it )
{
	int index = keys.indexOf( it );
	if ( index < 0 || !currentFilterWidget )
		return;
	QSharedPointer<Filter> f = currentFilterWidget->getFilter();
	if ( !f || f->getLength() <= 0 )
		return;

	double pts = alignPts( timeToPts( f, currentParam->graph.keys[index].x ) );
	lastPts = pts;
	updateCursor();
	emit seekTo( pts );
}



// The cursor goes to the previous or next key of the edited parameter.
void AnimItem::gotoKey( int direction )
{
	if ( !currentParam || !currentFilterWidget || cursorPos < 0 || cursorPos > 1 || keys.isEmpty() )
		return;

	int target = -1;
	int at = keyAtCursor( false );
	if ( at >= 0 )
		target = at + ( direction < 0 ? -1 : 1 );
	else {
		for ( int i = 0; i < currentParam->graph.keys.count(); ++i ) {
			double x = currentParam->graph.keys[i].x;
			if ( direction < 0 && x < cursorPos )
				target = i;
			else if ( direction > 0 && x > cursorPos ) {
				target = i;
				break;
			}
		}
	}

	if ( target >= 0 && target < keys.count() )
		seekToKey( keys[target] );
}



// The selected keys are deleted, or the key at the cursor: not the first and the last ones, which are the bounds
// of the animation. One undo step.
void AnimItem::deleteKeyAtCursor()
{
	QList<int> list = targetKeys();
	if ( list.count() == 1 ) {
		deleteKey( list[0] );
		return;
	}

	bool any = false;
	for ( int n = list.count() - 1; n >= 0; --n ) { // from the last one: the indices stay valid
		int index = list[n];
		if ( index < 1 || index > keys.count() - 2 )
			continue;
		if ( !any )
			clearMarks();
		any = true;
		removeKey( index );
	}
	if ( !any )
		return;
	syncSelection();
	commitEdit( false );
	update();
	emit updateFrame();
}



// ------------------------------------------------------------------ selection of keys

void AnimItem::setMarks( const QSet<int> &m )
{
	marked = m;
	for ( int i = 0; i < keys.count(); ++i )
		keys[i]->setMarked( marked.contains( i ) );
	update();
}



void AnimItem::toggleMark( KeyItem *it )
{
	int index = keys.indexOf( it );
	if ( index < 0 )
		return;
	QSet<int> m = marked;
	if ( m.contains( index ) )
		m.remove( index );
	else
		m.insert( index );
	setMarks( m );
}



void AnimItem::selectAllKeys()
{
	QSet<int> m;
	for ( int i = 0; i < keys.count(); ++i )
		m.insert( i );
	setMarks( m );
}



// The selected keys, or the key at the cursor if there is no selection.
QList<int> AnimItem::targetKeys()
{
	QList<int> list = marked.values();
	std::sort( list.begin(), list.end() );
	if ( list.isEmpty() ) {
		int index = keyAtCursor( false );
		if ( index >= 0 )
			list.append( index );
	}
	return list;
}



// A drag of a selected key moves all the selected ones: in time (the first and last keys of the animation excepted),
// with the keys of the synchronized parameters which are at the same time, and in value.
// The keys can't go past the ones which don't move, nor out of the range of the parameter.
void AnimItem::groupMove( KeyItem *it, QPointF mouse, QPointF startPos, QPointF startMouse )
{
	int index = keys.indexOf( it );
	if ( index < 0 || !dragBase.contains( currentParam ) )
		return;

	double w = plotWidth();
	double h = rect().height();
	QPointF center = startPos + mouse - startMouse + QPointF( HALFKEYSIZE, HALFKEYSIZE );
	const QList<AnimationKey> &base = dragBase[currentParam];
	QList<AnimationKey> &gk = currentParam->graph.keys;
	int last = base.count() - 1;

	// the times of the keys which move (interior ones of the edited parameter)
	QSet<double> times;
	foreach ( int j, marked ) {
		if ( j > 0 && j < last )
			times.insert( base[j].x );
	}
	QList<Parameter*> all;
	all.append( currentParam );
	all += ghostParams;
	auto moving = [&]( Parameter *p, const QList<AnimationKey> &b, int j ) {
		return j > 0 && j < b.count() - 1 && ( p == currentParam ? marked.contains( j ) : times.contains( b[j].x ) );
	};

	// time: the dragged key goes where the pointer is (cursor or frame), the others follow
	double dx = 0;
	if ( mouse.x() != startMouse.x() && index > 0 && index < last && !times.isEmpty() ) {
		dx = snapTime( xToTime( center.x() ), w ) - base[index].x;
		double eps = 2.0 / w;
		for ( int n = 0; n < all.count(); ++n ) {
			const QList<AnimationKey> &b = dragBase.contains( all[n] ) ? dragBase[all[n]] : all[n]->graph.keys;
			for ( int j = 1; j < b.count() - 1; ++j ) {
				if ( !moving( all[n], b, j ) )
					continue;
				int p = j - 1, q = j + 1;
				while ( p > 0 && moving( all[n], b, p ) )
					--p;
				while ( q < b.count() - 1 && moving( all[n], b, q ) )
					++q;
				dx = qMax( dx, b[p].x + eps - b[j].x );
				dx = qMin( dx, b[q].x - eps - b[j].x );
			}
		}
	}

	// value: the same change for all the selected keys, which keeps them in the range
	double dy = 0;
	if ( mouse.y() != startMouse.y() ) {
		dy = ( 1.0 - ( center.y() - BORDER ) / h ) - base[index].y;
		foreach ( int j, marked ) {
			dy = qMax( dy, -base[j].y );
			dy = qMin( dy, 1.0 - base[j].y );
		}
	}

	for ( int n = 0; n < all.count(); ++n ) {
		const QList<AnimationKey> &b = dragBase.contains( all[n] ) ? dragBase[all[n]] : all[n]->graph.keys;
		for ( int j = 1; j < b.count() - 1 && n > 0; ++j ) {
			if ( moving( all[n], b, j ) )
				all[n]->graph.keys[j].x = b[j].x + dx;
		}
	}
	foreach ( int j, marked ) {
		if ( j > 0 && j < last )
			gk[j].x = base[j].x + dx;
		gk[j].y = base[j].y + dy;
		keys[j]->setPos( timeToX( gk[j].x ) - HALFKEYSIZE, h - gk[j].y * h - HALFKEYSIZE + BORDER );
	}
	foreach ( int j, marked )
		propagateConstant( j );

	bool timeMoved = dx != 0;
	if ( timeMoved ) {
		timeDragged = true;
		dragIndex = index;
	}
	sendValue( gk[index].y, !timeMoved );
	update();
}



// ------------------------------------------------------------------ copy and paste

namespace {
struct ClipboardKey {
	double dt; // microseconds from the first copied key
	double value; // in the units of the parameter
	int type;
};
}
static QList<ClipboardKey> keyClipboard;



// The selected keys (or the key at the cursor) are remembered, with their distances in time.
bool AnimItem::copyKeys()
{
	QList<int> list = targetKeys();
	if ( list.isEmpty() || !currentFilterWidget )
		return false;
	QSharedPointer<Filter> f = currentFilterWidget->getFilter();
	if ( !f )
		return false;

	keyClipboard.clear();
	double t0 = timeToPts( f, currentParam->graph.keys[list[0]].x );
	foreach ( int i, list ) {
		const AnimationKey &k = currentParam->graph.keys[i];
		ClipboardKey c;
		c.dt = timeToPts( f, k.x ) - t0;
		c.value = currentParam->getUnnormalizedValue( k.y );
		c.type = k.keyType;
		keyClipboard.append( c );
	}
	return true;
}



void AnimItem::cutKeys()
{
	if ( copyKeys() )
		deleteKeyAtCursor();
}



// The copied keys are put at the cursor: the first one at the cursor, the others at the same distances in time
// (the keys at the same frame of existing ones replace their value and interpolation, those after the end of the
// effect are dropped). The pasted keys are selected.
void AnimItem::pasteKeys()
{
	if ( keyClipboard.isEmpty() || !currentParam || !currentFilterWidget || cursorPos < 0 || cursorPos > 1 )
		return;
	QSharedPointer<Filter> f = currentFilterWidget->getFilter();
	if ( !f || animSpan( f ) <= 0 || frameDuration <= 0 )
		return;

	double span = animSpan( f );
	double start = f->getPosition() + f->getPositionOffset();
	double pts0 = alignPts( lastPts );
	QList<AnimationKey> &gk = currentParam->graph.keys;
	QList<double> pasted;
	double h = rect().height();

	foreach ( const ClipboardKey &c, keyClipboard ) {
		double pts = pts0 + qRound64( c.dt / frameDuration ) * frameDuration;
		double x = ( pts - start ) / span;
		if ( x > 1 + frameDuration * 0.1 / span )
			continue;
		x = qBound( 0.0, x, 1.0 );
		double y = qBound( 0.0, currentParam->getNormalizedKeyValue( c.value ), 1.0 );

		int at = -1, pos = 0;
		for ( int i = 0; i < gk.count(); ++i ) {
			if ( qAbs( gk[i].x - x ) * span < frameDuration * 0.5 )
				at = i;
			if ( gk[i].x <= x )
				pos = i + 1;
		}

		if ( at >= 0 ) {
			// a key is already there: it takes the value and the interpolation
			gk[at].y = y;
			gk[at].keyType = c.type;
			keys[at]->setKeyType( c.type );
			keys[at]->setPos( timeToX( gk[at].x ) - HALFKEYSIZE, h - y * h - HALFKEYSIZE + BORDER );
			propagateConstant( at );
			pasted.append( gk[at].x );
		}
		else {
			pos = qBound( 1, pos, gk.count() - 1 );
			gk.insert( pos, AnimationKey( c.type, x, y ) );
			KeyItem *k = new KeyItem( this );
			k->setKeyType( c.type );
			k->setPos( timeToX( x ) - HALFKEYSIZE, h - y * h - HALFKEYSIZE + BORDER );
			keys.insert( pos, k );
			insertSyncedKeys( x );
			propagateConstant( pos );
			pasted.append( x );
		}
	}
	if ( pasted.isEmpty() )
		return;

	QSet<int> m;
	foreach ( double x, pasted ) {
		for ( int i = 0; i < gk.count(); ++i ) {
			if ( gk[i].x == x )
				m.insert( i );
		}
	}
	setMarks( m );
	syncSelection();
	commitEdit( false );
	update();
	emit updateFrame();
}



// The keyboard goes to the keys if the editor is shown, and the pointer is over it or the focus isn't in a text field
// (Ctrl+C in a field of an effect must copy its text).
bool AnimItem::editorHasKeyboard()
{
	if ( !currentParam || !scene() )
		return false;
	bool shown = false, over = false;
	foreach ( QGraphicsView *view, scene()->views() ) {
		if ( !view->isVisible() )
			continue;
		shown = true;
		if ( view->viewport()->rect().contains( view->viewport()->mapFromGlobal( QCursor::pos() ) ) )
			over = true;
	}
	if ( !shown )
		return false;
	QWidget *fw = qApp->focusWidget();
	bool text = fw && ( qobject_cast<QLineEdit*>( fw ) || qobject_cast<QAbstractSpinBox*>( fw ) ||
						qobject_cast<QTextEdit*>( fw ) || qobject_cast<QPlainTextEdit*>( fw ) );
	return over || !text;
}



void AnimItem::seekFromX( double x )
{
	if ( !currentFilterWidget || rect().width() <= 0 )
		return;
	QSharedPointer<Filter> f = currentFilterWidget->getFilter();
	if ( !f || f->getLength() <= 0 )
		return;

	// the cursor snaps to the keys which are a few pixels away
	double snapped = x;
	double best = SNAPKEY;
	for ( int i = 0; i < currentParam->graph.keys.count(); ++i ) {
		double kx = timeToX( currentParam->graph.keys[i].x );
		if ( qAbs( x - kx ) <= best ) {
			best = qAbs( x - kx );
			snapped = kx;
		}
	}

	double pts = alignPts( timeToPts( f, qBound( 0.0, xToTime( snapped ), 1.0 ) ) );
	lastPts = pts;
	updateCursor();
	emit seekTo( pts );
}



// The thumb of the scroll bar: the visible part of the effect on the track, which is as wide as the view.
QRectF AnimItem::scrollThumb()
{
	double w = rect().width();
	double trackW = viewWidth - 8;
	double thumbW = qMax( 12.0, trackW * viewWidth / w );
	double thumbX = scrollX + 4 + ( trackW - thumbW ) * ( scrollX / qMax( 1.0, w - viewWidth ) );
	return QRectF( thumbX, 1, thumbW, SCROLLBARH );
}



void AnimItem::mousePressEvent( QGraphicsSceneMouseEvent *event )
{
	// scroll bar: drag the thumb, or click on the track to put the thumb there
	if ( event->button() == Qt::LeftButton && zoom > 1 && event->scenePos().y() < SCROLLHIT ) {
		QRectF thumb = scrollThumb();
		double x = event->scenePos().x();
		barGrab = ( x >= thumb.left() && x <= thumb.right() ) ? x - thumb.left() : thumb.width() / 2;
		draggingBar = true;
		mouseMoveEvent( event );
		return;
	}

	// Shift and a drag on the background, as on the timeline: a rectangle selects the keys
	// (Ctrl too: added to the selection)
	if ( event->button() == Qt::LeftButton && currentParam && ( event->modifiers() & Qt::ShiftModifier ) ) {
		rubberBanding = true;
		rubberAdd = event->modifiers() & Qt::ControlModifier;
		rubberBase = rubberAdd ? marked : QSet<int>();
		rubberStart = event->scenePos();
		rubberRect = QRectF( rubberStart, rubberStart );
		setMarks( rubberBase );
		return;
	}

	if ( event->button() == Qt::LeftButton && currentParam ) {
		clearMarks();
		draggingCursor = true;
		seekFromX( event->scenePos().x() );
	}
	else
		event->ignore();
}



void AnimItem::mouseMoveEvent( QGraphicsSceneMouseEvent *event )
{
	if ( draggingBar ) {
		// the position of the mouse in the view: it doesn't depend on the scroll, which the view answers
		// to by replaying the mouse event (a measure in the scene would feed back and run away)
		double mouse = event->scenePos().x() - scrollX;
		if ( event->widget() )
			mouse = event->widget()->mapFromGlobal( event->screenPos() ).x();
		double trackW = viewWidth - 8;
		double thumbW = scrollThumb().width();
		double f = ( mouse - barGrab - 4 ) / qMax( 1.0, trackW - thumbW );
		scrollTo( qBound( 0.0, f, 1.0 ) * ( rect().width() - viewWidth ) );
		return;
	}
	if ( rubberBanding ) {
		rubberRect = QRectF( rubberStart, event->scenePos() ).normalized();
		QSet<int> m = rubberBase;
		for ( int i = 0; i < keys.count(); ++i ) {
			if ( rubberRect.contains( keys[i]->pos() + QPointF( HALFKEYSIZE, HALFKEYSIZE ) ) )
				m.insert( i );
		}
		setMarks( m );
		update();
		return;
	}
	if ( draggingCursor )
		seekFromX( event->scenePos().x() );
}



void AnimItem::mouseReleaseEvent( QGraphicsSceneMouseEvent *event )
{
	Q_UNUSED( event );
	if ( draggingBar ) {
		draggingBar = false;
		return;
	}
	if ( rubberBanding ) {
		rubberBanding = false;
		update();
		return;
	}
	draggingCursor = false;
	dragEnd.restart();
}



static bool sameKeys( const QList<AnimationKey> &a, const QList<AnimationKey> &b )
{
	if ( a.count() != b.count() )
		return false;
	for ( int i = 0; i < a.count(); ++i ) {
		if ( a[i].keyType != b[i].keyType || a[i].x != b[i].x || a[i].y != b[i].y )
			return false;
	}
	return true;
}



// Pushes an undo step if the graph of the edited parameter, or of one of the synchronized ones, differs from the last one.
void AnimItem::commitEdit( bool mergeable )
{
	if ( !currentParam || !currentFilterWidget )
		return;

	QList<Parameter*> all;
	all.append( currentParam );
	all += ghostParams;

	QList<AnimationChange> changes;
	for ( int i = 0; i < all.count(); ++i ) {
		Parameter *p = all[i];
		if ( !committed.contains( p ) || sameKeys( committed[p], p->graph.keys ) ) {
			committed[p] = p->graph.keys;
			continue;
		}
		AnimationChange change;
		change.param = p;
		change.oldKeys = committed[p];
		change.newKeys = p->graph.keys;
		changes.append( change );
		committed[p] = p->graph.keys;
	}

	if ( !changes.isEmpty() )
		emit animUndoCommand( currentFilterWidget->getFilter(), changes, mergeable );
}



void AnimItem::keyDragStarted( KeyItem *it, Qt::KeyboardModifiers modifiers )
{
	draggedKey = it;
	draggingKey = true;

	// a key of the selection drags all the selected keys: remember where they all are
	int index = keys.indexOf( it );
	groupDrag = marked.count() > 1 && marked.contains( index );
	dragBase.clear();
	if ( groupDrag ) {
		dragBase[currentParam] = currentParam->graph.keys;
		for ( int i = 0; i < ghostParams.count(); ++i )
			dragBase[ghostParams[i]] = ghostParams[i]->graph.keys;
	}
	else if ( !( modifiers & ( Qt::ControlModifier | Qt::ShiftModifier ) ) && !marked.contains( index ) )
		clearMarks(); // a click on another key: the selection is over
}



// The pointer over a key shows what a drag does, which depends on Ctrl and Shift: update it when they
// are pressed or released, not only when the mouse moves.
bool AnimItem::eventFilter( QObject *obj, QEvent *event )
{
	// the standard shortcuts act on the keys while the editor is shown: the shortcut of the application (copy
	// of the clips...) is overridden, the key press which follows is handled here
	if ( ( event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress ) && obj->isWidgetType() ) {
		QKeyEvent *ke = static_cast<QKeyEvent*>( event );
		int k = ke->key();
		if ( ke->modifiers() == Qt::ControlModifier && ( k == Qt::Key_C || k == Qt::Key_X || k == Qt::Key_V || k == Qt::Key_A )
				&& editorHasKeyboard() ) {
			if ( event->type() == QEvent::ShortcutOverride ) {
				ke->accept();
				return false;
			}
			if ( !ke->isAutoRepeat() ) {
				if ( k == Qt::Key_C )
					copyKeys();
				else if ( k == Qt::Key_X )
					cutKeys();
				else if ( k == Qt::Key_V )
					pasteKeys();
				else
					selectAllKeys();
			}
			return true;
		}
	}

	if ( ( event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease ) && scene() ) {
		QKeyEvent *ke = static_cast<QKeyEvent*>( event );
		if ( ke->key() == Qt::Key_Control || ke->key() == Qt::Key_Shift ) {
			if ( draggingKey && draggedKey ) {
				draggedKey->updateCursor( ke->modifiers(), true );
			}
			else {
				foreach ( QGraphicsView *view, scene()->views() ) {
					QWidget *vp = view->viewport();
					QPoint p = vp->mapFromGlobal( QCursor::pos() );
					if ( !vp->isVisible() || !vp->rect().contains( p ) )
						continue;
					foreach ( QGraphicsItem *it, view->items( p ) ) {
						KeyItem *key = dynamic_cast<KeyItem*>( it );
						if ( key && keys.contains( key ) ) {
							key->updateCursor( ke->modifiers(), false );
							return false;
						}
					}
				}
			}
		}
	}
	return false;
}



void AnimItem::keyReleased()
{
	// the key was dragged in time: the cursor and the video go to it
	if ( timeDragged && dragIndex >= 0 && dragIndex < keys.count() )
		seekToKey( keys[dragIndex] );
	timeDragged = false;
	draggingKey = false;
	draggedKey = NULL;
	groupDrag = false;
	dragBase.clear();
	dragEnd.restart();
	commitEdit( false );
}



void AnimItem::removeGraph()
{
	if ( currentParam ) {
		forgetDrag();
		while ( !currentParam->graph.keys.isEmpty() )
			currentParam->graph.keys.takeFirst();
		while ( !keys.isEmpty() )
			delete keys.takeFirst();
		commitEdit( false );

		sendValue( currentParam->getNormalizedKeyValue( currentParam->value.toDouble() ) );
		reset();
	}
}



void AnimItem::sendValue( double val, bool refresh )
{
	if ( currentParamWidget ) {
		currentParamWidget->animValueChanged( currentParam->getUnnormalizedValue( val ) );
		if ( refresh )
			emit updateFrame();
	}
}



// The overlay on the video moved the element: the value is set at the time of the cursor (a key is created
// there if needed), on the edited parameter and on the synchronized X and Y offsets.
void AnimItem::ovdUpdate( QList<OVDUpdateMessage> msg )
{
	if ( !msg.count() )
		return;

	int i;
	for ( i = 0; i < msg.count(); ++i ) {
		OVDUpdateMessage m = msg[i];
		m.filter->ovdUpdate( m.messageType, m.values );
	}

	bool changed = false;
	if ( currentParam && currentParamWidget && currentFilterWidget && currentFilterWidget->getFilter() == msg[0].filter ) {
		QSizeF ref = msg[0].filter->getOvdReference();
		QList<Parameter*> params;
		params.append( currentParam );
		params += ghostParams;

		for ( i = 0; i < msg.count(); ++i ) {
			OVDUpdateMessage m = msg[i];
			if ( m.messageType == "translate" && ref.width() > 0 && ref.height() > 0 ) {
				bool concerned = false;
				for ( int j = 0; j < params.count(); ++j )
					concerned = concerned || params[j]->id == "xOffset" || params[j]->id == "yOffset";
				if ( !concerned )
					continue;

				int index = keyAtCursor( true );
				if ( index < 0 )
					break;
				double keyX = currentParam->graph.keys[index].x;
				insertSyncedKeys( keyX );

				for ( int j = 0; j < params.count(); ++j ) {
					Parameter *p = params[j];
					// the translation is in pixels, the offsets are percents of the reference size
					double v;
					if ( p->id == "xOffset" )
						v = m.values.x() * 100.0 / ref.width();
					else if ( p->id == "yOffset" )
						v = m.values.y() * 100.0 / ref.height();
					else
						continue;

					if ( p == currentParam ) {
						currentParamWidget->animValueChanged( v );
						setKeyValue( index, v );
					}
					else {
						for ( int k = 0; k < p->graph.keys.count(); ++k ) {
							if ( p->graph.keys[k].x == keyX ) {
								p->graph.keys[k].y = qBound( 0.0, p->getNormalizedKeyValue( v ), 1.0 );
								propagateConstantData( p, k );
								break;
							}
						}
					}
				}
				changed = true;
				break;
			}
			else if ( m.messageType == "scale" && currentParam->id == "sizePercent" ) {
				int index = keyAtCursor( true );
				if ( index < 0 )
					break;
				currentParamWidget->animValueChanged( m.values.x() );
				setKeyValue( index, m.values.x() );
				changed = true;
				break;
			}
		}
	}

	emit ovdValueChanged( currentParamWidget );
	if ( changed ) {
		commitEdit( true );
		update();
	}
	emit updateFrame();
}



void AnimItem::keyValueChanged( Parameter *p, QVariant val )
{
	double value;

	switch ( p->type ) {
		case Parameter::PDOUBLE:
		case Parameter::PINPUTDOUBLE:
			value = val.toDouble() / 100.0;
			break;
		case Parameter::PINT:
			value = val.toDouble();
			break;
		default:
			return;
	}

	// the value applies at the time of the cursor: a key is created there if needed
	int index = keyAtCursor( true );
	if ( index < 0 )
		return;
	selectIndex( index );
	setKeyValue( index, value );
	commitEdit( true );
	update();
	emit updateFrame();
}



// Creates the key items from the graph of the current parameter (a flat one if it has none yet).
void AnimItem::buildKeys()
{
	forgetDrag();
	while ( !keys.isEmpty() )
		delete keys.takeFirst();
	marked.clear();

	double h = rect().height();

	if ( !currentParam->graph.keys.count() ) {
		double val = currentParam->getNormalizedKeyValue( currentParam->value.toDouble() );
		currentParam->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 0, val ) );
		currentParam->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 1, val ) );
	}

	for ( int i = 0; i < currentParam->graph.keys.count(); ++i ) {
		KeyItem *k = new KeyItem( this );
		k->setKeyType( currentParam->graph.keys[i].keyType );
		double x = timeToX( currentParam->graph.keys[i].x ) - HALFKEYSIZE;
		double y = h - currentParam->graph.keys[i].y * h - HALFKEYSIZE + BORDER;
		k->setPos( x, y );
		keys.append( k );
	}

	committed[currentParam] = currentParam->graph.keys;
}



// The graph of the parameter was changed from outside (undo/redo): reload the keys.
// Returns false if the editor isn't showing this parameter.
bool AnimItem::refresh( Parameter *p )
{
	if ( !currentParam || currentParam != p )
		return false;

	buildKeys();
	for ( int i = 0; i < ghostParams.count(); ++i )
		committed[ghostParams[i]] = ghostParams[i]->graph.keys;
	syncSelection();
	update();
	emit updateFrame();
	return true;
}



void AnimItem::setCurrentParam( FilterWidget *f, ParameterWidget *pw, Parameter *p )
{
	FilterWidget *previous = currentFilterWidget;
	reset();

	// the zoom stays while the parameters of the same effect are edited
	if ( f != previous && zoom != 1 ) {
		zoom = 1;
		relayout();
		scrollX = 0;
		emit viewChanged( rect().width(), scrollX );
	}

	while ( !keys.isEmpty() )
		delete keys.takeFirst();

	if ( !p || !pw || !f ) {
		update();
		return;
	}

	currentParam = p;
	currentParamWidget = pw;
	currentFilterWidget = f;

	buildKeys();
	// Ctrl and Shift change what a drag does
	qApp->installEventFilter( this );
	currentFilterWidget->setAnimActive( currentParam );
	updateCursor();
	syncSelection();
	connect( currentParamWidget, SIGNAL(keyValueChanged(Parameter*,QVariant)), this, SLOT(keyValueChanged(Parameter*,QVariant)) );

	update();
}



bool AnimItem::filterDeleted( Clip *c, QSharedPointer<Filter> f )
{
	Q_UNUSED( c );

	if ( currentFilterWidget && currentFilterWidget->getFilter() == f ) {
		setCurrentParam( NULL, NULL, NULL );
		return true;
	}
	return false;
}



void AnimItem::quitEditor()
{
	reset();
	if ( zoom != 1 ) {
		zoom = 1;
		relayout();
		scrollX = 0;
		emit viewChanged( rect().width(), scrollX );
	}
}



void AnimItem::setSize( const QSize &size )
{
	viewWidth = size.width();
	height = size.height();
	relayout();
	scrollX = qBound( 0.0, scrollX, qMax( 0.0, rect().width() - viewWidth ) );
	emit viewChanged( rect().width(), scrollX );
}



// Size of the item from the one of the view and the zoom, and the keys in place.
void AnimItem::relayout()
{
	double w = viewWidth * zoom;
	double h = height - BORDER - BOTTOMBORDER;
	setRect( 0, BORDER, w, h );
	if ( currentParam ) {
		for ( int i = 0; i < keys.count(); ++i ) {
			double x = timeToX( currentParam->graph.keys[i].x ) - HALFKEYSIZE;
			double y = h - currentParam->graph.keys[i].y * h - HALFKEYSIZE + BORDER;
			keys[i]->setPos( x, y );
		}
	}
	update();
}



// Zoom limit: a frame is a few pixels wide.
double AnimItem::maxZoom()
{
	if ( currentFilterWidget && frameDuration > 0 && viewWidth > 0 ) {
		QSharedPointer<Filter> f = currentFilterWidget->getFilter();
		if ( f && f->getLength() > 0 )
			return qMax( 1.0, ( animSpan( f ) / frameDuration * MAXFRAMEWIDTH + 2 * MARGINX ) / viewWidth );
	}
	return 1;
}



// The time under the mouse stays under it.
void AnimItem::zoomAt( double factor, double sceneX )
{
	double newZoom = qBound( 1.0, zoom * factor, maxZoom() );
	if ( newZoom == zoom )
		return;

	double t = xToTime( sceneX );
	double offset = sceneX - scrollX;
	zoom = newZoom;
	relayout();
	scrollX = qRound( qBound( 0.0, timeToX( t ) - offset, qMax( 0.0, rect().width() - viewWidth ) ) );
	emit viewChanged( rect().width(), scrollX );
}



void AnimItem::scrollTo( double x )
{
	x = qRound( qBound( 0.0, x, qMax( 0.0, rect().width() - viewWidth ) ) ); // whole pixels, like the view
	if ( x == scrollX )
		return;
	scrollX = x;
	emit viewChanged( rect().width(), scrollX );
	update();
}



void AnimItem::hoverMoveEvent( QGraphicsSceneHoverEvent *event )
{
	Q_UNUSED( event );
	hover( HintBar::ANIMGRAPH );
}



void AnimItem::hoverLeaveEvent( QGraphicsSceneHoverEvent *event )
{
	Q_UNUSED( event );
	hover( HintBar::NONE );
}



void AnimItem::wheelEvent( QGraphicsSceneWheelEvent *event )
{
	if ( event->modifiers() & Qt::ControlModifier )
		zoomAt( qPow( 1.0015, event->delta() ), event->scenePos().x() );
	else if ( zoom > 1 )
		scrollTo( scrollX - event->delta() );
	else {
		event->ignore();
		return;
	}
	event->accept();
}



// While zoomed the cursor (playing, or put by a click on the video) must stay in the view.
void AnimItem::ensureCursorVisible()
{
	if ( zoom <= 1 || cursorPos < 0 || cursorPos > 1 || draggingCursor )
		return;

	double x = timeToX( cursorPos );
	if ( x > scrollX + viewWidth - CURSORMARGIN )
		scrollTo( x - viewWidth * 0.1 );
	else if ( x < scrollX + CURSORMARGIN )
		scrollTo( x - viewWidth * 0.5 );
}



void AnimItem::itemSelected( KeyItem *it )
{
	int i;

	for ( i = 0; i < keys.count(); ++i ) {
		if ( keys[i] == it ) {
			sendValue( currentParam->graph.keys[i].y );
			currentKeyIndex = i;
			notifyKeyType( i );
		}
		keys[i]->setSelected( false );
	}
	it->setSelected( true );
	update();
}



// A time (normalized) for a dragged key: the cursor if it is close, else the nearest frame.
double AnimItem::snapTime( double v, double width )
{
	if ( cursorPos >= 0 && cursorPos <= 1 && qAbs( v - cursorPos ) * width <= SNAPCURSOR )
		return cursorPos;

	if ( currentFilterWidget && frameDuration > 0 ) {
		QSharedPointer<Filter> f = currentFilterWidget->getFilter();
		if ( f && animSpan( f ) > 0 ) {
			double start = f->getPosition() + f->getPositionOffset();
			double pts = qRound64( timeToPts( f, v ) / frameDuration ) * frameDuration;
			return ( pts - start ) / animSpan( f );
		}
	}
	return v;
}



void AnimItem::itemMove( KeyItem *it, QPointF mouse, QPointF startPos, QPointF startMouse )
{
	if ( groupDrag ) {
		groupMove( it, mouse, startPos, startMouse );
		return;
	}

	int index = keys.indexOf( it );
	double w = plotWidth();
	double h = rect().height();
	AnimationKey &key = currentParam->graph.keys[index];
	double oldX = key.x;

	QPointF center = startPos + mouse - startMouse + QPointF( HALFKEYSIZE, HALFKEYSIZE );

	// the time (or the value) is only changed if the key is dragged in time (or in value):
	// it must not drift when only the other one changes
	bool timeDrag = mouse.x() != startMouse.x();
	bool valueDrag = mouse.y() != startMouse.y();

	// the keys of the synchronized parameters which are at the same time move with this one
	QList< QPair<Parameter*, int> > others;

	double newX = oldX;
	if ( index == 0 )
		newX = 0;
	else if ( index == keys.count() - 1 )
		newX = 1;
	else if ( timeDrag ) {
		others = syncedKeysAt( oldX, true );

		// the key can't go past its neighbors, nor those of the synchronized keys
		double eps = 2.0 / w;
		double lo = currentParam->graph.keys[index-1].x + eps;
		double hi = currentParam->graph.keys[index+1].x - eps;
		for ( int i = 0; i < others.count(); ++i ) {
			QList<AnimationKey> &ok = others[i].first->graph.keys;
			lo = qMax( lo, ok[others[i].second - 1].x + eps );
			hi = qMin( hi, ok[others[i].second + 1].x - eps );
		}
		// neighbors closer than the room it needs: the key does not move in time, or the order of the keys would break
		if ( lo <= hi )
			newX = qMax( lo, qMin( hi, snapTime( xToTime( center.x() ), w ) ) );
	}

	key.x = newX;
	for ( int i = 0; i < others.count(); ++i )
		others[i].first->graph.keys[others[i].second].x = newX;
	if ( valueDrag )
		key.y = qBound( 0.0, 1.0 - ( center.y() - BORDER ) / h, 1.0 );
	it->setPos( timeToX( newX ) - HALFKEYSIZE, h - key.y * h - HALFKEYSIZE + BORDER );

	propagateConstant( index );
	// the cursor stays where it was while the key is dragged in time: it is the reference the key snaps to
	bool timeMoved = newX != oldX;
	if ( timeMoved ) {
		timeDragged = true;
		dragIndex = index;
	}
	sendValue( key.y, !timeMoved );
	update();
}



void AnimItem::mouseDoubleClickEvent( QGraphicsSceneMouseEvent *event )
{
	int i;

	if ( !currentParam || ( zoom > 1 && event->scenePos().y() < SCROLLHIT ) )
		return;

	double w = plotWidth();
	double h = rect().height();
	double x = qBound( 0.0, xToTime( event->scenePos().x() ), 1.0 );
	double y = qBound( 0.0, 1.0 - ( event->scenePos().y() - BORDER ) / h, 1.0 );

	for ( i = 1; i < currentParam->graph.keys.count(); ++i ) {
		if ( x < currentParam->graph.keys[i].x ) {
			// the new key snaps to the cursor or to a frame, between its neighbors
			double eps = 2.0 / w;
			double lo = currentParam->graph.keys[i-1].x + eps;
			double hi = currentParam->graph.keys[i].x - eps;
			if ( lo <= hi )
				x = qMax( lo, qMin( hi, snapTime( x, w ) ) );

			clearMarks();
			currentParam->graph.keys.insert( i, AnimationKey( AnimationKey::LINEAR, x, y ) );
			KeyItem *k = new KeyItem( this );
			k->setPos( timeToX( x ) - HALFKEYSIZE, h - y * h - HALFKEYSIZE + BORDER );
			keys.insert( i, k );
			itemSelected( k );
			insertSyncedKeys( x );
			commitEdit( false );
			break;
		}
	}

	emit updateFrame();
}



void AnimItem::notifyKeyType( int index )
{
	int type = -1;
	if ( currentParam && index >= 0 && index < currentParam->graph.keys.count() )
		type = currentParam->graph.keys[index].keyType;
	emit keyTypeChanged( type );
}



// Sets the interpolation of a key, and of the synchronized ones (no undo step).
void AnimItem::setKeyType( int index, int type )
{
	QList< QPair<Parameter*, int> > others = syncedKeysAt( currentParam->graph.keys[index].x, false );

	currentParam->graph.keys[index].keyType = type;
	if ( type == AnimationKey::CONSTANT )
		propagateConstant( index );
	keys[index]->setKeyType( type );

	for ( int i = 0; i < others.count(); ++i ) {
		others[i].first->graph.keys[others[i].second].keyType = type;
		if ( type == AnimationKey::CONSTANT )
			propagateConstantData( others[i].first, others[i].second );
	}
}



// Sets the interpolation of several keys: one undo step.
void AnimItem::applyKeyType( const QList<int> &indices, int type )
{
	if ( indices.isEmpty() )
		return;
	foreach ( int index, indices )
		setKeyType( index, type );
	commitEdit( false );

	notifyKeyType( indices[0] );
	update();
	emit updateFrame();
}



void AnimItem::keyDoubleClicked( KeyItem *it )
{
	int index = keys.indexOf( it );

	// linear, ease in, ease out, ease in/out, and again: constant is not in the cycle, it changes the value of the next key
	// (it's set with its button)
	int type;
	switch ( currentParam->graph.keys[index].keyType ) {
		case AnimationKey::LINEAR: type = AnimationKey::EASEIN; break;
		case AnimationKey::EASEIN: type = AnimationKey::EASEOUT; break;
		case AnimationKey::EASEOUT: type = AnimationKey::CURVE; break;
		default: type = AnimationKey::LINEAR; // also from constant
	}
	// on a key of the selection the change applies to all the selected keys
	QList<int> list;
	list.append( index );
	if ( marked.contains( index ) )
		list = targetKeys();
	applyKeyType( list, type );
}



// Interpolation buttons of the editor: the selected keys, or the key at the cursor (created if there is none).
// The last key has no interpolation (nothing follows it).
void AnimItem::setKeyTypeAtCursor( int type )
{
	QList<int> list = marked.isEmpty() ? QList<int>() : targetKeys();
	if ( list.isEmpty() ) {
		int index = keyAtCursor( true );
		if ( index < 0 )
			return;
		list.append( index );
	}
	applyKeyType( list, type );
}



void AnimItem::keyDeleteRequested( KeyItem *it )
{
	int index = keys.indexOf( it );

	// the first and last keys are the bounds of the animation
	if ( !currentParam || index < 1 || index > keys.count() - 2 )
		return;

	// the request comes from the key's own mouse event: delete it afterwards
	QMetaObject::invokeMethod( this, "deleteKey", Qt::QueuedConnection, Q_ARG( int, index ) );
}



// Removes a key (and the synchronized ones at the same time), without an undo step.
// A key which is held is a pointer: where the keys are deleted or built again (Del, Ctrl+X, Ctrl+Z) the drag is over, or it would go on
// with a key which is not there and freeze the cursor of the editor.
void AnimItem::forgetDrag()
{
	draggingKey = false;
	draggedKey = NULL;
	groupDrag = false;
	timeDragged = false;
	dragBase.clear();
}



void AnimItem::removeKey( int index )
{
	forgetDrag();
	QList< QPair<Parameter*, int> > others = syncedKeysAt( currentParam->graph.keys[index].x, true );

	delete keys.takeAt( index );
	currentParam->graph.keys.removeAt( index );

	// the synchronized keys at the same time are deleted too
	for ( int i = 0; i < others.count(); ++i ) {
		others[i].first->graph.keys.removeAt( others[i].second );
		propagateConstantData( others[i].first, others[i].second - 1 );
	}

	// a constant key before the deleted one now holds up to the new next key
	propagateConstant( index - 1 );
}



void AnimItem::deleteKey( int index )
{
	if ( !currentParam || index < 1 || index > keys.count() - 2 )
		return;

	clearMarks();
	removeKey( index );
	syncSelection();
	commitEdit( false );
	update();
	emit updateFrame();
}



// The keys of the synchronized parameters which are exactly at the same time as a key of the edited one.
QList< QPair<Parameter*, int> > AnimItem::syncedKeysAt( double x, bool interiorOnly )
{
	QList< QPair<Parameter*, int> > list;
	for ( int i = 0; i < ghostParams.count(); ++i ) {
		QList<AnimationKey> &k = ghostParams[i]->graph.keys;
		for ( int j = interiorOnly ? 1 : 0; j < ( interiorOnly ? k.count() - 1 : k.count() ); ++j ) {
			if ( k[j].x == x ) {
				list.append( QPair<Parameter*, int>( ghostParams[i], j ) );
				break;
			}
		}
	}
	return list;
}



// A key was created at this time on the edited parameter: create one on the synchronized parameters,
// at the value of their curve so that it doesn't change.
void AnimItem::insertSyncedKeys( double x )
{
	for ( int i = 0; i < ghostParams.count(); ++i ) {
		AnimationGraph &g = ghostParams[i]->graph;
		int pos = 0;
		while ( pos < g.keys.count() && g.keys[pos].x <= x )
			++pos;
		if ( pos == 0 || pos == g.keys.count() || g.keys[pos-1].x == x )
			continue;
		g.keys.insert( pos, AnimationKey( g.keys[pos-1].keyType, x, g.valueAt( x ) ) );
	}
}



void AnimItem::propagateConstantData( Parameter *p, int index )
{
	QList<AnimationKey> &k = p->graph.keys;
	if ( index < 0 || index >= k.count() )
		return;

	int i = index;
	while ( i != k.count() - 1 && k[i].keyType == AnimationKey::CONSTANT ) {
		k[i+1].y = k[i].y;
		++i;
	}
	i = index;
	while ( i > 0 && k[i-1].keyType == AnimationKey::CONSTANT ) {
		k[i-1].y = k[i].y;
		--i;
	}
}



void AnimItem::propagateConstant( int index )
{
	int i = index;
	while ( i != keys.count() - 1 && currentParam->graph.keys[i].keyType == AnimationKey::CONSTANT ) {
		currentParam->graph.keys[i+1].y = currentParam->graph.keys[i].y;
		keys[i+1]->setY( keys[i]->y() );
		++i;
	}
	i = index;
	while ( i > 0 && currentParam->graph.keys[i-1].keyType == AnimationKey::CONSTANT ) {
		currentParam->graph.keys[i-1].y = currentParam->graph.keys[i].y;
		keys[i-1]->setY( keys[i]->y() );
		--i;
	}
}



// Quarters of the value range, a time scale from the start of the effect, and the frames when they are wide enough.
// Only the visible part is drawn: the item is as wide as the zoomed effect.
void AnimItem::paintGrid( QPainter *painter, int w, int h )
{
	double vx0 = scrollX - 2, vx1 = scrollX + viewWidth + 2;

	QPen pen( QColor(225, 225, 165) );
	pen.setStyle( Qt::DotLine );
	painter->setPen( pen );
	for ( int k = 1; k < 4; ++k )
		painter->drawLine( QPointF( vx0, BORDER + h * k / 4 ), QPointF( vx1, BORDER + h * k / 4 ) );

	QSharedPointer<Filter> f = currentFilterWidget ? currentFilterWidget->getFilter() : QSharedPointer<Filter>();
	if ( !f || animSpan( f ) <= 0 )
		return;

	// pts are in microseconds, the scale goes from the first to the last frame
	double seconds = animSpan( f ) / 1000000.0;
	double pxPerSec = w / seconds;

	if ( frameDuration > 0 ) {
		double framePx = frameDuration / animSpan( f ) * w;
		if ( framePx >= 6 ) {
			painter->setPen( QColor(200, 200, 140) );
			for ( qint64 n = qMax( 0, (int)( ( vx0 - MARGINX ) / framePx ) ); MARGINX + n * framePx <= vx1; ++n ) {
				int x = (int)( MARGINX + n * framePx );
				painter->drawLine( x, BORDER, x, BORDER + 4 );
			}
		}
	}

	static const double steps[] = { 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 30, 60, 120, 300, 600, 1800, 3600 };
	double step = steps[sizeof(steps) / sizeof(steps[0]) - 1];
	for ( unsigned i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i ) {
		if ( steps[i] * pxPerSec >= 50 ) {
			step = steps[i];
			break;
		}
	}

	for ( qint64 n = qMax( 1, (int)( ( vx0 - MARGINX ) / ( step * pxPerSec ) ) ); ; ++n ) {
		double t = n * step;
		if ( t > seconds || MARGINX + t * pxPerSec > vx1 )
			break;
		int x = (int)( MARGINX + t * pxPerSec );
		painter->setPen( pen );
		painter->drawLine( x, BORDER, x, BORDER + h );
		painter->setPen( QColor(170, 170, 120) );
		painter->drawText( x + 2, BORDER + h - 2, QString( "%1 s" ).arg( t, 0, 'g', 6 ) );
	}
}



// Draws the curve of a parameter. The edited one is colored by interpolation type, the others by the given color.
// Only the visible part is drawn.
void AnimItem::paintGraph( QPainter *painter, Parameter *p, int w, int h, const QColor *color )
{
	int i, j;
	QPen pen;
	pen.setWidth( 1 );
	int vx0 = (int)scrollX - 2, vx1 = (int)( scrollX + viewWidth ) + 2;

	for ( i = 0; i < p->graph.keys.count() - 1; ++i ) {
		int x1 = MARGINX + p->graph.keys[i].x * w;
		int x2 = MARGINX + p->graph.keys[i+1].x * w;
		if ( x2 <= x1 || x2 < vx0 || x1 > vx1 )
			continue;
		double y1 = p->graph.keys[i].y;
		double y2 = p->graph.keys[i+1].y;
		int type = p->graph.keys[i].keyType;

		if ( color )
			pen.setColor( *color );
		else
			pen.setColor( KeyItem::typeColor( type ) );
		painter->setPen( pen );

		int first = qMax( x1, vx0 );
		double ipol = AnimationKey::interpolate( type, y1, y2, (double)( first - x1 ) / (double)( x2 - x1 ) );
		int lastX = first;
		int lastY = h - (ipol * h);
		painter->drawPoint( lastX, lastY + BORDER );
		for ( j = first + 1; j < qMin( x2 + 1, vx1 + 1 ); ++j ) {
			ipol = AnimationKey::interpolate( type, y1, y2, (double)(j - x1) / (double)( x2 - x1 ) );
			int y = h - (ipol * h);
			painter->drawLine( lastX, lastY + BORDER, j, y + BORDER );
			lastX = j;
			lastY = y;
		}
	}
}



void AnimItem::setGhosts( const QList<Parameter*> &params, const QList<QColor> &colors )
{
	ghostParams = params;
	ghostColors = colors;
	for ( int i = 0; i < ghostParams.count(); ++i )
		committed[ghostParams[i]] = ghostParams[i]->graph.keys;
	update();
}



QRectF AnimItem::boundingRect() const
{
	return QGraphicsRectItem::boundingRect().adjusted( 0, -rect().top(), 0, 0 );
}



QPainterPath AnimItem::shape() const
{
	QPainterPath path;
	path.addRect( boundingRect() );
	return path;
}



void AnimItem::paint( QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget )
{
	QGraphicsRectItem::paint( painter, option, widget );

	// the graph can be empty while it is being removed
	if ( !currentParam || currentParam->graph.keys.isEmpty() )
		return;

	int i, w = plotWidth(), h = rect().height(); // w: from the first frame to the last one
	QPen pen;
	pen.setWidth( 1 );

	paintGrid( painter, w, h );

	// the curves of the other parameters, behind the edited one
	for ( i = 0; i < ghostParams.count(); ++i ) {
		QColor color = ghostColors[i];
		color.setAlpha( 160 );
		paintGraph( painter, ghostParams[i], w, h, &color );
	}
	paintGraph( painter, currentParam, w, h, NULL );

	if ( cursorPos >= 0 && cursorPos <= 1 ) {
		pen.setColor( QColor(128, 128, 128) );
		painter->setPen( pen );
		int x = MARGINX + (int)( cursorPos * w );
		painter->drawLine( x, BORDER, x, BORDER + h );

		// value of the parameter under the cursor
		double v = currentParam->getUnnormalizedValue( currentParam->graph.valueAt( cursorPos ) );
		QString text = QString::number( v, 'f', currentParam->type == Parameter::PINT ? 0 : 2 ) + currentParam->suffix;

		// time from the start of the effect (pts are in microseconds)
		QSharedPointer<Filter> f = currentFilterWidget->getFilter();
		if ( f )
			text += QString( "  (%1 s)" ).arg( cursorPos * animSpan( f ) / 1000000.0, 0, 'f', 2 );
		int tw = painter->fontMetrics().horizontalAdvance( text );
		int tx = ( x + 4 + tw < scrollX + viewWidth ) ? x + 4 : x - 4 - tw;
		painter->setPen( QColor(80, 80, 80) );
		painter->drawText( tx, BORDER + painter->fontMetrics().ascent() + 2, text );
	}

	if ( rubberBanding ) {
		painter->setPen( selectionRectPen() );
		painter->setBrush( selectionRectBrush() );
		painter->drawRect( rubberRect );
	}

	// scroll bar when zoomed
	if ( zoom > 1 ) {
		QRectF track( scrollX + 4, 1, viewWidth - 8, SCROLLBARH );
		painter->setRenderHint( QPainter::Antialiasing );
		painter->setPen( QPen( QColor(200, 200, 140), 1 ) );
		painter->setBrush( QColor(240, 240, 190) );
		painter->drawRoundedRect( track, 3, 3 );
		painter->setPen( Qt::NoPen );
		painter->setBrush( draggingBar ? QColor(120, 120, 80) : QColor(160, 160, 110) );
		painter->drawRoundedRect( scrollThumb(), 3, 3 );
	}
}
