#ifndef TIMELINE_H
#define TIMELINE_H

#include <QGraphicsScene>
#include <QTimer>
#include <QPropertyAnimation>
#include <QStringList>
#include <QUndoStack>

#include "engine/scene.h"
#include "clipviewitem.h"
#include "cursorviewitem.h"
#include "rulerviewitem.h"
#include "trackviewitem.h"
#include "transitionviewitem.h"
#include "clipeffectviewitem.h"
#include "selectwindowitem.h"

#include "gui/clipboard.h"



class TopWindow;
class TransitionViewItem;



class DroppedCut
{
public:
	DroppedCut() : enterPos(0) {
		reset();
	}
	void destroy() {
		delete clipItem;
		delete clip;
		reset();
	}
	void reset() {
		clipItem = NULL;
		clip = NULL;
		shown = false;
	}
	
	ClipViewItem *clipItem;
	Clip* clip;
	bool shown;
	double enterPos;
};



class TimelineScroller
{
public:
	TimelineScroller() : running(false) {}

	bool running;
	double moveStartPosition;
	double scrollBarStartPosition;
};



class Timeline : public QGraphicsScene
{
	Q_OBJECT
	Q_PROPERTY( qreal animZoom READ getCurrentZoom WRITE setCurrentZoom )
public:
	Timeline( TopWindow *parent, QUndoStack *stack );
	~Timeline();
	
	void clipItemCanMove( ClipViewItem *clip, QPointF mouse, double clipStartPos, QPointF clipStartMouse, bool unsnap, bool multiMove, bool allTracks );
	void clipItemMoved( ClipViewItem *clip, QPointF clipMouseStart, bool multiMove, bool allTracks );
	void clipItemCanResize( ClipViewItem *clip, int way, QPointF mouse, double clipStartPos, double clipStartLen, QPointF clipStartMouse, bool unsnap );
	// resizing an end of a clip, what comes after following it
	void clipItemCanTrim( ClipViewItem *clip, int way, QPointF mouse, double clipStartLen, QPointF clipStartMouse, bool unsnap, bool allTracks );
	void clipItemTrimmed( ClipViewItem *clip, int way, bool allTracks );
	void commandRipple( Clip *clip, int track, bool atStart, double length, QList<Clip*> followers, QList<int> ltracks, double delta );
	void clipItemResized( ClipViewItem *clip, int way );
	
	void effectCanMove( QPointF mouse, double clipStartPos, QPointF clipStartMouse, bool unsnap );
	void effectMoved( QPointF clipMouseStart );
	void effectCanResize( int way, QPointF mouse, double clipStartPos, double clipStartLen, QPointF clipStartMouse, bool unsnap );
	void effectResized( int way );
	// the effects of a preset of the list on a blank clip
	void addPreset( Clip *clip, int row );
	// the pictures of the clips of a source which has changed
	void refreshThumbs( Source *source );
	// Puts the part of a source between its in and out points at the playhead,
	// on the active track. Inserting pushes what follows (of all tracks with
	// allTracks), overwriting replaces what is there. The playhead goes after
	// the new clip. Returns why nothing has been done, or an empty string.
	QString placeSource( Source *source, bool overwrite, bool allTracks );
	void moveCursor( double pts );

	// The marked zone, the part to export. Its bounds are set at the playhead,
	// the frame there being the first or the last one of the zone.
	void markZoneStart();
	void markZoneEnd();
	void clearZone();
	bool getZone( double &start, double &end ) { return scene && scene->getZone( start, end ); }
	// even one which is empty, after the end of the timeline
	bool hasZoneBounds() const { return scene && (scene->getZoneIn() >= 0 || scene->getZoneOut() >= 0); }
	// as shown on the ruler
	QRectF zoneRect() const { return ruler->zoneRect(); }
	void commandPlayhead( double pts );
	// Alt+drag: an end of a clip rolls the cut with its neighbour, the clip itself slips
	void clipItemCanRoll( ClipViewItem *clip, int way, QPointF mouse, QPointF clipStartMouse, bool unsnap );
	void clipItemRolled( ClipViewItem *clip, int way );
	void clipItemSlip( ClipViewItem *clip, QPointF mouse, QPointF clipStartMouse );
	void clipItemSlipped( ClipViewItem *clip );
	void commandRoll( Clip *left, Clip *right, int track, double delta );
	void commandSlip( Clip *clip, int track, double start );
	void previewEffect();
	
	void transitionSelected( TransitionViewItem *it );
	void clipDoubleClicked();
	// a new drag starts
	void dragStarts() { movingItems.clear(); movingOrigins.clear(); slipping = NULL; }
	// what the pointer is over, a HintBar::Context
	void hover( int context ) { emit hovered( context ); }
	void clipRightClick( ClipViewItem *cv );
	
	void trackPressed( QPointF p );
	// the track under this point becomes the active one
	void chooseTrack( QPointF p );
	// for the overview of the whole timeline
	Scene* getScene() const { return scene; }
	// microseconds per pixel, as drawn now
	double shownZoom() const { return currentZoom; }
	double playheadTime() const { return cursor->x() * currentZoom; }
	// at once, the scale closest to the one showing this duration on these pixels
	void setZoomShowing( double duration, int pixels );
	// while true, the view does not follow the playhead
	void holdView( bool hold ) { viewHeld = hold; }

	// as shown by the margin at the left of the view
	int trackCount() const { return tracks.count(); }
	QRectF trackRect( int index ) const { return tracks.at( index )->sceneBoundingRect().adjusted( 0, 0.5, 0, -0.5 ); }
	int activeTrack() const { return qBound( 0, cursor->getActiveTrack(), qMax( 0, tracks.count() - 1 ) ); }
	void trackPressedRightBtn( TrackViewItem *t, QPoint p );
	// The sound or the picture cut, or given back: of clips, or of all those of a track, in one step of the history.
	void muteClips( const QList<Clip*> &clips, bool video, bool mute );
	void muteTrack( int track, bool video, bool mute );
	bool trackMuted( int track, bool video ) const;
	// the sound or the picture of a clip is cut, itself or by its track
	bool clipMuted( Clip *c, bool video ) const;
	// of the selected clips, or of the active track if none is selected: cut, unless all are cut already
	void toggleMute( bool video );
	QList<Clip*> selectedClips();
	// those of them which have a transition
	QList<Clip*> selectedTransitionClips();
	// The filter, with those of the other selected clips which a setting made on it goes to as well: for a transition, the one of the same
	// kind and type; for an effect, the same one of the clip (the second of its type goes to the second of the others).
	QList< QSharedPointer<Filter> > filtersSharingSettings( QSharedPointer<Filter> f );
	void trackSelectWindow( QPointF p );
	void trackSelectWindowMove( QPointF p );
	void trackSelectWindowRelease(bool extend);
	void itemSelected( AbstractViewItem *it, bool extend = false, bool moreToCome = false );

	void startMoveTimeline();
	
	void playheadMoved( double p );
	
	void trackRemoved( int index );
	void trackAdded( int index );
	void addTrack( int index, bool noUndo = false );
	
	void thumbResultReady( ThumbRequest result );
	
	// around the playhead
	void zoomInOut( bool in );
	// around a time, which stays at this pixel of the view
	void zoomAt( bool in, double time, double viewX );
	// of all tracks, kept between TRACKHEIGHTMIN and TRACKHEIGHTMAX
	void setTrackHeight( int height );
	void selectAll();
	void editCopy(ClipBoard *clipboard);
	void editCut(ClipBoard *clipboard);
	void editPaste(ClipBoard *clipboard);
	
	void commandAddClip(QList<Clip*> clips, QList<int> ltracks, QList<Transition*> tails);
	void commandRemoveClip(QList<Clip*> clips, QList<int> ltracks);
	void commandMoveClip(Clip *clip, bool multi, int oldTrack, int newTrack, double pos, Transition *trans, Transition *tail);
	void commandResizeClip(Clip *clip, bool resizeStart, int track, double position, double length, Transition *trans);
	void commandClipSpeed(Clip *c, int track, double speed, double length, Transition *tail);
	void commandSplitClip(Clip *c, Clip *c1, Clip *c2, int track, Transition *trans, Transition *tail, bool redo);
	void commandEffectAddRemove(QList<Clip*> clips, QList<int> ltracks, QList< QSharedPointer<Filter> > filters, bool isVideo, QList<int> indexes, bool remove);
	void commandTrackAddRemove(int index, bool remove, bool noparent = false);
	void commandEffectMove(Clip *c, double newPos, bool isVideo, int index);
	void commandEffectResize(Clip *c, bool resizeStart, double offset, double position, double length, bool video, int effectIndex);
	void commandEffectBypass(Clip *c, const QList< QSharedPointer<Filter> > &filters, bool bypass);
	void commandEffectReorder(Clip *c, int track, int oldIndex, int newIndex, bool isVideo);
	void commandClipMute(const QList<Clip*> &clips, bool video, bool mute);
	void commandTrackMute(int track, bool video, bool mute);
	void commandEffectParam(QSharedPointer<Filter> filter, Parameter *param, QVariant value);
	void refreshSelection() { itemSelected( getSelectedClip() ); }
	ClipViewItem* selectedClip() { return getSelectedClip(); }
	void commandEffectAnim(QSharedPointer<Filter> filter, const QList<AnimationChange> &changes, bool useNewKeys);
	void commandTransitionChanged(Clip *clip, QSharedPointer<Filter> oldFilter, QString newFilter, bool isVideo, bool undo);
	
public slots:
	void nextEdge();
	void previousEdge();

	void viewMouseMove( QPointF pos );
	void viewMouseLeave();
	void viewSizeChanged( const QSize &size );
	// the first line of the scene which is seen
	void viewScrolled( qreal top );
	void setCursorPos( double pts, bool isPlaying );
	
	void setScene( Scene *s );
	// the one the edits of the scene shown go to
	void setUndoStack( QUndoStack *stack ) { undoStack = stack; }
	// the position of the playhead, on a frame
	double playheadFrame() const;
	void addFilter( ClipViewItem *clip, QString fx, int index = -1 );

public:
	// Two clips of a track which follow each other: they touch, or they overlap already by a transition.
	struct Cut {
		Cut() : a( NULL ), b( NULL ), track( -1 ) {}
		Clip *a, *b;
		int track;
	};
	// the cut after a clip, or before it
	bool cutAfter( ClipViewItem *clip, Cut &cut );
	bool cutBefore( ClipViewItem *clip, Cut &cut );
	// the cuts between the selected clips (when two are selected at least), or else those at the playhead
	QList<Cut> cutsToJoin();
	// Makes the transitions, centered on the cuts, with the media which the clips have beyond their cuts, so that the length of the
	// timeline does not change: one step of the history. Returns how many are made; problem tells what could not be done.
	// With overlap, the clips are not made longer: the second one of each cut, and those which follow it on the track, move
	// earlier so that the two clips overlap, and the timeline gets shorter. With allTracks, what comes after on the other
	// tracks moves with them.
	int addTransitions( const QList<Cut> &cuts, double length, const QString &video, const QString &audio, QString &problem, bool overlap = false,
		bool allTracks = false );
	// the command: asks what the transition is made of, then makes it
	void addTransition();
	void addTransitionAt( const QList<Cut> &cuts );

public slots:
	void splitCurrentClip();
	// the selected clips; with ripple, what follows them closes the gap
	void deleteClips( bool ripple, bool allTracks );
	
	void filtersDeleted( Clip *c, QList< QSharedPointer<Filter> > filters );
	void filterReordered( Clip *c, bool video, int index, int newIndex );
	// disables or enables effects of a clip
	void filtersBypassed( Clip *c, QList< QSharedPointer<Filter> > filters, bool bypass );
	void paramUndoCommand(QSharedPointer<Filter> f, Parameter *p, QVariant oldValue, QVariant newValue);
	void animUndoCommand(QSharedPointer<Filter> f, QList<AnimationChange> changes, bool mergeable);
	// the settings changed by a handle on the picture
	void ovdDragStarted(QSharedPointer<GLFilter> f);
	void ovdDragFinished();
	void commitOvdDrag();
	
	void transitionChanged(Clip *clip, QString filterName, bool isVideo);
	// the type chosen in the settings: for the transitions of all the selected clips
	void selectionTransitionChanged(Clip *clip, QString filterName, bool isVideo);
	// a transition of the lists dropped on the one of a clip
	void dropTransition( TransitionViewItem *it, QString identifier, bool isVideo );
	
	void showEffect( bool isVideo, int index );
	
	void addSelectionToTimeline();
	// a clip of another timeline, at the playhead; false if it is refused, which is said
	bool insertTimeline( Scene *other );
	
protected:
	/*void mousePressEvent ( QGraphicsSceneMouseEvent *e );
	void mouseMoveEvent( QGraphicsSceneMouseEvent *e );
	void mouseReleaseEvent( QGraphicsSceneMouseEvent *e );*/
	void wheelEvent( QGraphicsSceneWheelEvent *e );
	
	ClipViewItem* effectDropTarget( const QMimeData *mime, const QPointF &pos );
	// the row of the compound effect dragged from the list, -1 if it is not one
	int presetDragged( const QMimeData *mime ) const;
	// the clip a compound effect dragged over a point goes to (not the one being made of it), NULL if there is none
	ClipViewItem* presetDropTarget( const QMimeData *mime, const QPointF &pos );
	// its effects are added to the clip, all in one step of the undo
	void dropPreset( ClipViewItem *target, int row );
	void hideDroppedCut();
	TransitionViewItem* transitionDropTarget( const QMimeData *mime, const QPointF &pos, bool &video, QString &identifier );
	void dragEnterEvent( QGraphicsSceneDragDropEvent *event );
	void dragLeaveEvent( QGraphicsSceneDragDropEvent *event );
	void dragMoveEvent( QGraphicsSceneDragDropEvent *event );
	void dropEvent( QGraphicsSceneDragDropEvent *event );
	
private slots:
	// Checks, a moment after the edits, that the clips shown are where the clips are: what the playback
	// plays is the second. If not, the details are kept in a file and the user is told once.
	void checkViews();
	void slotUpdateAfterEdit();
	
private:
	void clipsAdded( const QList<Clip*> &added, int activeTrack, bool empty );
	void updateAfterEdit(bool doFrame, bool doLength);
	void updateLength();
	void startZoom( bool in );
	// the zone on the ruler, after a change of its bounds, the duration or the zoom
	void updateZone();
	ClipViewItem* getSelectedClip();
	void updateStabilize(Clip *clip, Filter *f, bool stop);
	int getTrack( const QPointF &p );
	ClipViewItem* getClipViewItem(Clip *clip, int track);
	// several sources dragged together, placed one after the other
	bool startGroupDrag( const QString &rows, const QString &mime, const QString &filename );
	void moveGroupDrag( const QPointF &scenePos );
	void hideGroupDrag();
	void destroyGroupDrag();
	void dropGroupDrag();
	// the clips moving together when all tracks are moved
	void collectMovingItems( double from );
	void splitClip( ClipViewItem *cv, double pts );
	// the clip of a track which goes on both sides of a time, NULL if none
	Clip* clipAcross( int track, double pts );
	// false if a time is inside a transition, or too close to one to cut there
	bool canCutAt( int track, double pts );
	// a clip view and its transition
	void placeClipView( ClipViewItem *cv, double position );
	// the view of a clip as the engine has it
	void syncClipView( Clip *clip, int track );
	// the transitions of the first moving clip of each track
	void updateMovingTransitions( bool remove );
	void snapMove( AbstractViewItem *item, double &pos, double mouseX, double itemScenePos, bool limit = false );
	void snapResize( AbstractViewItem *item, int way, double &len, double mouseX, double itemScenePos );

	void updateTransitions( ClipViewItem *clip, bool remove );
	
	void clipThumbRequest( ClipViewItem *it, bool start );
	
	qreal getCurrentZoom();
	void setCurrentZoom( qreal z );
	
	CursorViewItem *cursor;
	RulerViewItem *ruler;
	double zoom, currentZoom;
	int viewWidth;
	
	QList<TrackViewItem*> tracks;
	
	QList<AbstractViewItem*> selectedItems;
	// The clips moving together, only during a drag. Not their transitions:
	// those are removed and made again while dragging.
	QList<AbstractViewItem*> movingItems;
	// where they were, during a trim
	QList<double> movingOrigins;
	ClipEffectViewItem *effectItem;
	
	Scene *scene;
	TopWindow *topParent;
	
	DroppedCut droppedCut;
	QList<DroppedCut> droppedGroup;
	SelectWindowItem *selectWindowItem;
	
	QPropertyAnimation *zoomAnim;
	
	QPointF mouseScenePosition;
	
	bool forceEnsureVisible;
	bool viewHeld;
	// what a zoom with the wheel keeps in place, if anchored
	bool anchored;
	double anchorTime, anchorX;

	TimelineScroller timelineScroller;
	
	// the clip being slipped and where it started in its file
	Clip *slipping;
	double slipOrigin;
	QUndoStack *undoStack;
	// the settings as they were when a handle on the picture was taken
	struct OvdSetting {
		QSharedPointer<Filter> filter;
		Parameter *param;
		QVariant value;
	};
	QList<OvdSetting> ovdSettings;
	// the composer applies the last move of the handle when it draws the next picture
	QTimer ovdTimer;
	// what was done last, for the report of a check which fails
	QTimer checkTimer;
	QStringList recentEdits;
	QString lastMoveEvent;
	bool inconsistencyReported;
	void noteEdit( const QString &what );
	QString snapshot();
	QStringList viewMismatches();
	QString viewsReport( const QStringList &mismatches );
	
signals:
	void zoneChanged();
	// the tracks or the active one have changed
	void tracksShownChanged();
	// what the overview shows has changed
	void overviewChanged();
	void ensureVisible( const QGraphicsItem* );
	void centerOn( const QGraphicsItem* );
	void seekTo( double );
	void animGraphRestored( QList<Parameter*> params );
	void updateFrame();
	void clipSelected( ClipViewItem* );
	void showTransition();
	void showEffects();
	void hovered( int );
	void clipAddedToTimeline( Profile );
	// sources have been dropped on the timeline
	void clipsDropped();
	void trackRequest( bool, int );
	// the effects of a clip are to be kept as a compound effect
	void presetRequested( Clip* );
};

#endif //TIMELINE_H
