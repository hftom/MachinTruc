extern "C" {
#include <libavutil/avutil.h>
}

#include <QStatusBar>
#include "gui/ask.h"
#include <QDrag>
#include <QApplication>
#include <QRandomGenerator>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileSystemModel>
#include <QMessageBox>
#include <QInputDialog>
#include <QActionGroup>
#include <QMenu>
#include <QShortcut>
#include <QStyle>
#include <QDir>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QComboBox>

#include "gui/appdrag.h"
#include "timeline/typeitem.h"
#include "gui/vumeter.h"
#include "gui/presets.h"
#include "gui/scopes.h"
#include "timeline/clipviewitem.h"
#include "engine/util.h"
#include "gui/topwindow.h"
#include "version.h"
#include <movit/version.h>
#include "gui/monitorswitch.h"
#include "timeline/timelineoverview.h"
#include "effectdemo.h"
#include "input/input_image.h"
#include "input/input_ff.h"
#include "engine/audioanalysis.h"
#include <QScrollBar>
#include <QVBoxLayout>
#include "renderingdialog.h"

static void setStatusAlert( QStatusBar *bar, bool alert );
#include "projectprofiledialog.h"

namespace {

class SimpleFileIconProvider : public QFileIconProvider
{
public:
	QIcon icon( const QFileInfo &info ) const override
	{
		if ( info.isDir() )
			return QApplication::style()->standardIcon( QStyle::SP_DirIcon );
		return QApplication::style()->standardIcon( QStyle::SP_FileIcon );
	}

	QIcon icon( IconType type ) const override
	{
		switch ( type ) {
			case Folder:
				return QApplication::style()->standardIcon( QStyle::SP_DirIcon );
			case File:
			default:
				return QApplication::style()->standardIcon( QStyle::SP_FileIcon );
		}
	}
};

void configureFileDialog( QFileDialog &dialog )
{
	dialog.setOption( QFileDialog::DontUseNativeDialog, true );
	dialog.setOption( QFileDialog::DontUseCustomDirectoryIcons, true );
	dialog.setViewMode( QFileDialog::Detail );

	QFileSystemModel *model = dialog.findChild<QFileSystemModel*>();
	if ( model ) {
		model->setIconProvider( new SimpleFileIconProvider );
	}
}

}

#define VIDEOCLEARDELAY 200
#define AUTORECOVERY "autorecovery.mct"
#define RECENTPROJECTS "recentProjects"
#define REOPENLASTPROJECT "reopenLastProject"
#define MAXRECENTPROJECTS 10



TopWindow::TopWindow()
	: openSourcesCounter( 0 ),
	projectLoader( NULL ),
	loadingBackup( false ),
	thumbnailer( new Thumbnailer() )
{
	setupUi( this );
	// used by updateInOutPoints, called before the menus are filled
	clearZoneAction = new QAction( tr("Clear the zone"), this );
	demoSource = NULL;
	demoSourceB = NULL;
	demo = timelineBeforeDemo = false;
	monitorKey = "none";
	demoLoop = NULL;
	demoLength = DEMOLENGTH;
	setWindowIcon(QIcon(":/toolbar/icons/machintruc.png"));

	qRegisterMetaType<OVDUpdateMessage>();

	seekSlider = new SeekSlider( baseVideoWidget );
	seekSlider->setObjectName(QString::fromUtf8("seekSlider"));
	seekSlider->setFocusPolicy(Qt::NoFocus);
	seekSlider->setMaximum(999);
	seekSlider->setPageStep(10);
	seekSlider->setOrientation(Qt::Horizontal);
	seekSlider->setInvertedAppearance(false);
	seekSlider->setInvertedControls(false);
	seekSlider->setTickPosition( QSlider::NoTicks );
	seekSlider->setTickInterval( 0 );
	horizontalLayout_2->insertWidget( 9, seekSlider );
	
	connect( thumbnailer, SIGNAL(resultReady()), thumbnailer, SLOT(gotResult()) );
	connect( thumbnailer, SIGNAL(thumbReady(ThumbRequest)), this, SLOT(thumbResultReady(ThumbRequest)) );

	sampler = new Sampler();
	// audio levels, on the right of the video
	vuMeter = new VuMeter( sampler->getMetronom()->getAudioMeter(), baseVideoWidget );
	gridLayout_3->addWidget( vuMeter, 0, 1 );
	timeline = new Timeline( this, undoStackOf( sampler->getCurrentScene() ) );

	timelineView = new TimelineGraphicsView( 0 );
	timelineView->addTrackMargin();
	timelineView->setFocusPolicy( Qt::NoFocus );
	timelineView->setAlignment( Qt::AlignLeft | Qt::AlignTop );
	timelineView->setScene( timeline );
	timelineView->setAcceptDrops( true );
	// the overview takes the place of the horizontal scroll bar
	timelineView->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
	timelineOverview = new TimelineOverview( timeline, timelineView );
	QWidget *timelinePage = new QWidget();
	QVBoxLayout *timelineLayout = new QVBoxLayout( timelinePage );
	timelineLayout->setContentsMargins( 0, 0, 0, 0 );
	timelineLayout->setSpacing( 1 );
	// shown when the project has several timelines
	timelineTabs = new QTabBar();
	timelineTabs->setDrawBase( false );
	timelineTabs->setExpanding( false );
	timelineTabs->setTabsClosable( true );
	timelineTabs->setFocusPolicy( Qt::NoFocus );
	timelineTabs->setContextMenuPolicy( Qt::CustomContextMenu );
	timelineTabs->hide();
	connect( timelineTabs, &QTabBar::currentChanged, this, [this]( int i ){ if ( i >= 0 ) switchTimeline( i ); } );
	connect( timelineTabs, &QTabBar::tabCloseRequested, this, [this]( int i ){ deleteTimeline( i ); } );
	connect( timelineTabs, &QTabBar::customContextMenuRequested, this, &TopWindow::timelineTabMenu );
	timelineLayout->addWidget( timelineTabs );
	timelineLayout->addWidget( timelineView );
	timelineLayout->addWidget( timelineOverview );
	timelineStackedWidget->addWidget( timelinePage );
	connect( timeline, SIGNAL(overviewChanged()), timelineOverview, SLOT(update()) );
	connect( timeline, SIGNAL(tracksShownChanged()), timelineOverview, SLOT(update()) );
	connect( timelineView->horizontalScrollBar(), SIGNAL(valueChanged(int)), timelineOverview, SLOT(update()) );
	connect( timelineView->horizontalScrollBar(), SIGNAL(rangeChanged(int,int)), timelineOverview, SLOT(update()) );

	connect( this, SIGNAL(setCursorPos(double,bool)), timeline, SLOT(setCursorPos(double,bool)) );
	connect( timeline, SIGNAL(seekTo(double)), this, SLOT(timelineSeek(double)) );
	connect( timeline, SIGNAL(ensureVisible(const QGraphicsItem*)), this, SLOT(ensureVisible(const QGraphicsItem*)) );
	connect( timeline, SIGNAL(centerOn(const QGraphicsItem*)), this, SLOT(centerOn(const QGraphicsItem*)) );
	connect( timeline, SIGNAL(updateFrame()), sampler, SLOT(updateFrame()) );
	connect( timeline, SIGNAL(updateFrame()), timeline, SLOT(update()) );
	connect( timeline, SIGNAL(clipAddedToTimeline(Profile)), this, SLOT(clipAddedToTimeline(Profile)) );
	connect( timeline, SIGNAL(clipsDropped()), this, SLOT(showTimelineInPlayer()) );
	connect( timeline, SIGNAL(presetRequested(Clip*)), this, SLOT(saveAsPreset(Clip*)) );
	connect( timeline, SIGNAL(trackRequest(bool,int)), this, SLOT(trackRequest(bool,int)) );
	connect( timelineView, SIGNAL(sizeChanged(const QSize&)), timeline, SLOT(viewSizeChanged(const QSize&)) );
	connect( timelineView, SIGNAL(viewMouseMove(QPointF)), timeline, SLOT(viewMouseMove(QPointF)) );
	connect( timelineView, SIGNAL(viewMouseLeave()), timeline, SLOT(viewMouseLeave()) );
	connect( timeline, SIGNAL(tracksShownChanged()), timelineView, SLOT(updateMargin()) );
	connect( timelineView, SIGNAL(scrolled(qreal)), timeline, SLOT(viewScrolled(qreal)) );
	hintBar = new HintBar();
	statusBar()->addWidget( hintBar, 1 );
	statusBar()->setSizeGripEnabled( false );
	// the usual color again once the message is gone
	connect( statusBar(), &QStatusBar::messageChanged, this, [this]( const QString &text ){ if ( text.isEmpty() ) setStatusAlert( statusBar(), false ); } );
	connect( timeline, SIGNAL(hovered(int)), hintBar, SLOT(setContext(int)) );

	animEditor = new AnimEditor( 0 );
	connect( animEditor, SIGNAL(hovered(int)), hintBar, SLOT(setContext(int)) );
	connect( this, SIGNAL(setCursorPos(double,bool)), animEditor, SLOT(setCursorPos(double,bool)) );
	connect( animEditor, SIGNAL(seekTo(double)), this, SLOT(animEditorSeek(double)) );
	connect( animEditor, SIGNAL(animUndoCommand(QSharedPointer<Filter>,QList<AnimationChange>,bool)),
			 timeline, SLOT(animUndoCommand(QSharedPointer<Filter>,QList<AnimationChange>,bool)) );
	connect( timeline, SIGNAL(animGraphRestored(QList<Parameter*>)), this, SLOT(animGraphRestored(QList<Parameter*>)) );
	connect( animEditor, SIGNAL(quitEditor()), this, SLOT(quitEditor()) );
	connect( animEditor, SIGNAL(updateFrame()), sampler, SLOT(updateFrame()) );
	// volume changes are visible on the waveforms
	connect( animEditor, SIGNAL(updateFrame()), timeline, SLOT(update()) );
	timelineStackedWidget->addWidget( animEditor );

	sourcePage = new ProjectSourcesPage( sampler );
	connect( sourcePage, SIGNAL(requestBuiltinThumb(QString,int)), this, SLOT(requestBuiltinThumb(QString,int)));
	connect( sourcePage, SIGNAL(sourceActivated()), this, SLOT(sourceActivated()) );
	connect( sourcePage, SIGNAL(activeSourceClicked()), this, SLOT(showActiveSource()) );
	connect( sourcePage, SIGNAL(patternPreviewed(Source*)), this, SLOT(showPattern(Source*)) );
	connect( sourcePage, SIGNAL(presetPreviewed(int)), this, SLOT(showPreset(int)) );
	connect( sourcePage, SIGNAL(openSourcesBtnClicked()), this, SLOT(openSources()) );
	connect( sourcePage, SIGNAL(addSelectionToTimeline()), timeline, SLOT(addSelectionToTimeline()) );
	sourcePage->populateBuiltins();

	fxPage = new FxPage();
	connect( animEditor, SIGNAL(ovdValueChanged(ParameterWidget*)), fxPage, SIGNAL(ovdValueChanged(ParameterWidget*)) );
	connect( timeline, SIGNAL(clipSelected(ClipViewItem*)), fxPage, SLOT(clipSelected(ClipViewItem*)) );
	connect( timeline, SIGNAL(showEffects()), fxToolButton, SLOT(click()) );
	connect( fxPage, SIGNAL(filtersDeleted(Clip*,QList< QSharedPointer<Filter> >)),
			 timeline, SLOT(filtersDeleted(Clip*,QList< QSharedPointer<Filter> >)) );
	connect( fxPage, SIGNAL(filtersDeleted(Clip*,QList< QSharedPointer<Filter> >)),
			 animEditor, SLOT(filtersDeleted(Clip*,QList< QSharedPointer<Filter> >)) );
	connect( fxPage, &FxPage::filterAdded, this, [this](){ leaveDemo(); } );
	connect( fxPage, SIGNAL(demoRequested(QString,QString)), this, SLOT(showDemo(QString,QString)) );
		connect( fxPage, SIGNAL(filterAdded(ClipViewItem*,QString,int)), timeline, SLOT(addFilter(ClipViewItem*,QString,int)) );
	connect( fxPage, SIGNAL(filterReordered(Clip*,bool,int,int)), timeline, SLOT(filterReordered(Clip*,bool,int,int)) );
	connect( fxPage, SIGNAL(filtersBypassed(Clip*,QList< QSharedPointer<Filter> >,bool)),
		timeline, SLOT(filtersBypassed(Clip*,QList< QSharedPointer<Filter> >,bool)) );
	connect( fxPage, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)),
			 timeline, SLOT(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)) );
	connect( fxPage, SIGNAL(updateFrame()), sampler, SLOT(updateFrame()) );
	connect( fxPage, SIGNAL(updateFrame()), timeline, SLOT(update()) );
	connect( fxPage, SIGNAL(editAnimation(FilterWidget*,ParameterWidget*,Parameter*)),
			 this, SLOT(editAnimation(FilterWidget*,ParameterWidget*,Parameter*)) );
	connect( fxPage, SIGNAL(showEffect(bool,int)), timeline, SLOT(showEffect(bool,int)) );
	connect( fxPage, SIGNAL(currentFilterChanged(int)), this, SLOT(hideAnimEditor(int)) );
	connect( fxPage, SIGNAL(compileShaderRequest(ThumbRequest)), this, SLOT(clipThumbRequest(ThumbRequest)) );
	connect( fxPage, SIGNAL(filterCopy(QList< QSharedPointer<Filter> >,bool)), this, SLOT(filterCopy(QList< QSharedPointer<Filter> >,bool)) );

	fxSettingsPage = new FxSettingsPage();
	connect( timeline, SIGNAL(clipSelected(ClipViewItem*)), fxSettingsPage, SLOT(clipSelected(ClipViewItem*)) );
	connect( timeline, SIGNAL(showTransition()), fxSettingsToolButton, SLOT(click()) );
	connect( fxSettingsPage, SIGNAL(transitionDemoRequested(QString,QString,bool)), this, SLOT(showTransitionDemo(QString,QString,bool)) );
	connect( fxSettingsPage, SIGNAL(updateFrame()), sampler, SLOT(updateFrame()) );
	connect( fxSettingsPage, SIGNAL(updateFrame()), timeline, SLOT(update()) );
	connect( fxSettingsPage, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)),
			 timeline, SLOT(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)) );
	connect( fxSettingsPage, SIGNAL(transitionChanged(Clip*,QString,bool)), timeline, SLOT(selectionTransitionChanged(Clip*,QString,bool)) );

	stackedWidget->addWidget( sourcePage );
	stackedWidget->addWidget( fxPage );
	stackedWidget->addWidget( fxSettingsPage );
	qApp->installEventFilter( this );
	connect( stackedWidget, &QStackedWidget::currentChanged, [this](){ fxPage->setHasKeys( false ); leaveDemo(); } );
	connect( stackedWidget, SIGNAL(currentChanged(int)), this, SLOT(hideAnimEditor(int)) );

	QHBoxLayout *layout = new QHBoxLayout;
	layout->setContentsMargins( 0, 0, 0, 0 );
	vw = new VideoWidget( glWidget );
	layout->addWidget( vw );
	glWidget->setLayout( layout );

	connect( vw, SIGNAL(ovdUpdateSignal(QList<OVDUpdateMessage>)), animEditor, SLOT(ovdUpdate(QList<OVDUpdateMessage>)) );
	connect( vw, &VideoWidget::ovdDragStarted, timeline, &Timeline::ovdDragStarted );
	connect( vw, &VideoWidget::ovdDragFinished, timeline, &Timeline::ovdDragFinished );
	connect( vw, SIGNAL(playPause()), this, SLOT(videoPlayPause()) );
	connect( vw, SIGNAL(dragRequested()), this, SLOT(dragFromPreview()) );
	connect( vw, SIGNAL(overlayHovered(int)), this, SLOT(videoOverlayHovered(int)) );
	connect( vw, SIGNAL(wheelSeek(int)), sampler, SLOT(wheelSeek(int)) );
	connect( vw, SIGNAL(newComposerContext(GLWorkContext*)), this, SLOT(setComposerContext(GLWorkContext*)) );
	connect( vw, SIGNAL(newMetronomContext(GLWorkContext*)), sampler, SLOT(setMetronomContext(GLWorkContext*)) );
	connect( vw, SIGNAL(newThumbContext(GLWorkContext*)), this, SLOT(setThumbContext(GLWorkContext*)) );
	connect( sampler->getMetronom(), SIGNAL(newFrame(Frame*)), vw, SLOT(showFrame(Frame*)) );
	connect( sampler->getMetronom(), SIGNAL(currentFramePts(double)), this, SLOT(currentFramePts(double)) );
	connect( vw, SIGNAL(frameShown(Frame*)), sampler->getMetronom(), SLOT(setLastFrame(Frame*)) );
	connect( sampler, SIGNAL(newFrame(Frame*)), vw, SLOT(showFrame(Frame*)) );
	connect( sampler, SIGNAL(paused(bool)), this, SLOT(composerPaused(bool)) );
	connect( sampler, SIGNAL(modeSwitched()), this, SLOT(modeSwitched()) );

	connect( sampler->getMetronom(), SIGNAL(osdMessage(const QString&,int)), vw, SLOT(showOSDMessage(const QString&,int)) );
	connect( sampler->getMetronom(), SIGNAL(osdTimer(bool)), vw, SLOT(showOSDTimer(bool)) );
	connect( this, SIGNAL(startOSDTimer(bool)), vw, SLOT(showOSDTimer(bool)) );

	// undo and redo are squares as wide as the buttons of the pages
	{
		int side = clipsToolButton->sizeHint().width();
		undoToolButton->setFixedSize( side, side );
		redoToolButton->setFixedSize( side, side );
	}
	connect( clipsToolButton, SIGNAL(clicked()), this, SLOT(showProjectClipsPage()) );
	connect( fxToolButton, SIGNAL(clicked()), this, SLOT(showFxPage()) );
	connect( fxSettingsToolButton, SIGNAL(clicked()), this, SLOT(showFxSettingsPage()) );

	connect( playToolButton, SIGNAL(toggled(bool)), this, SLOT(playPause(bool)) );
	connect( previousToolButton, SIGNAL(clicked()), this, SLOT(seekPrevious()) );
	connect( nextToolButton, SIGNAL(clicked()), this, SLOT(seekNext()) );
	connect( backwardToolButton, SIGNAL(clicked()), this, SLOT(seekBackward()) );
	connect( forwardToolButton, SIGNAL(clicked()), this, SLOT(seekForward()) );

	connect( seekSlider, SIGNAL(valueChanged(int)), this, SLOT(seek(int)) );

	connect( inButton, SIGNAL(clicked()), this, SLOT(setInPoint()) );
	connect( outButton, SIGNAL(clicked()), this, SLOT(setOutPoint()) );
	inButton->setShortcut( QKeySequence( "I" ) );
	inButton->setToolTip( tr("Set in point (I)") );
	outButton->setShortcut( QKeySequence( "O" ) );
	outButton->setToolTip( tr("Set out point (O)") );
	connect( sourcePage, SIGNAL(inOutPointsCleared()), this, SLOT(updateInOutPoints()) );
	connect( sourcePage, SIGNAL(sourcePropertiesChanged(Source*)), this, SLOT(sourcePropertiesChanged(Source*)) );

	demoLoop = new DemoLoop( sampler, this );
	demoLoop->restarted = [this](){
		composerPaused( false );
		vw->showOSDMessage( demoMessage, demoLength / MICROSECOND );
	};
	connect( switchButton, SIGNAL(toggled(bool)), sampler, SLOT(switchMode(bool)) );
	connect( switchButton, &QAbstractButton::toggled, this, [this]( bool timelineShown ){
		if ( timelineShown ) {
			demo = false;
			demoLoop->setRunning( false );
		}
	} );
	vw->setProperty( "hintContext", HintBar::PLAYER );
	hintBar->watch( vw );
	QWidget *sources = sourcePage->findChild<QWidget*>( "sourceListWidget" );
	sources->setProperty( "hintContext", HintBar::SOURCES );
	hintBar->watch( sources );
	foreach ( QString name, QStringList() << "videoGraphView" << "audioGraphView" ) {
		QWidget *view = fxPage->findChild<QWidget*>( name );
		view->setProperty( "hintContext", HintBar::GRAPH );
		hintBar->watch( view );
	}
	foreach ( QString name, QStringList() << "videoEffectsListView" << "audioEffectsListView" ) {
		QWidget *view = fxPage->findChild<QWidget*>( name );
		view->setProperty( "hintContext", HintBar::EFFECTLIST );
		hintBar->watch( view );
	}
	connect( switchButton, SIGNAL(toggled(bool)), this, SLOT(updateInOutPoints()) );
	switchButton->setToolTip( tr("What the player shows: the source selected, or the timeline (S)") );
	new QShortcut( QKeySequence( "S" ), this, SLOT(switchMonitor()) );
	connect( timeline, SIGNAL(zoneChanged()), this, SLOT(updateInOutPoints()) );
	updateInOutPoints();

	//HACK: add actions to this widget to get shortcuts working with ubuntu's appmenu-qt5
	addAction( actionNewProject ); 				connect( actionNewProject, SIGNAL(triggered()), this, SLOT(newProject()) );
	addAction( actionSave );					connect( actionSave, SIGNAL(triggered()), this, SLOT(saveProject()) );
	addAction( actionSaveAs );					connect( actionSaveAs, SIGNAL(triggered()), this, SLOT(saveProjectAs()) );
	addAction( actionOpen );					connect( actionOpen, SIGNAL(triggered()), this, SLOT(openProject()) );
	recentMenu = new QMenu( tr("Recent projects"), this );
	menuFile->insertMenu( actionSave, recentMenu );
	reopenAction = new QAction( tr("Open the last project at startup"), this );
	reopenAction->setCheckable( true );
	reopenAction->setChecked( appConfig.value( REOPENLASTPROJECT, false ).toBool() );
	connect( reopenAction, &QAction::toggled, [this]( bool b ){ appConfig.setValue( REOPENLASTPROJECT, b ); } );
	menuFile->insertAction( actionSave, reopenAction );
	// the documentation will join this menu
	QMenu *menuHelp = menuBar()->addMenu( tr("&Help") );
	menuHelp->addAction( tr("&About MachinTruc..."), this, SLOT(about()) );
	// closing the window asks to save, and is the only way out
	menuFile->addSeparator();
	actionQuit = menuFile->addAction( tr("&Quit"), this, SLOT(close()), QKeySequence::Quit );
	connect( menuFile, SIGNAL(aboutToShow()), this, SLOT(fillRecentMenu()) );
	addAction( actionPlayPause );				connect( actionPlayPause, SIGNAL(triggered()), this, SLOT(videoPlayPause()) );
	addAction( actionForward );					connect( actionForward, SIGNAL(triggered()), this, SLOT(playForward()) );
	addAction( actionBackward );				connect( actionBackward, SIGNAL(triggered()), this, SLOT(playBackward()) );
	addAction( actionFrameByFrame );			connect( actionFrameByFrame, SIGNAL(triggered()), this, SLOT(seekNext()) );
	addAction( actionFrameByFrameBackward );	connect( actionFrameByFrameBackward, SIGNAL(triggered()), this, SLOT(seekPrevious()) );
	addAction( actionNextEdge );				connect( actionNextEdge, SIGNAL(triggered()), timeline, SLOT(nextEdge()) );
	addAction( actionPreviousEdge );			connect( actionPreviousEdge, SIGNAL(triggered()), timeline, SLOT(previousEdge()) );
	addAction( actionSlower );					connect( actionSlower, SIGNAL(triggered()), this, SLOT(playSlower()) );
	addAction( actionZoomIn );					connect( actionZoomIn, SIGNAL(triggered()), this, SLOT(zoomIn()) );
	addAction( actionZoomOut );					connect( actionZoomOut, SIGNAL(triggered()), this, SLOT(zoomOut()) );
	addAction( actionCopy );					connect( actionCopy, SIGNAL(triggered()), this, SLOT(editCopy()) );
	addAction( actionCut );						connect( actionCut, SIGNAL(triggered()), this, SLOT(editCut()) );
	addAction( actionPaste );					connect( actionPaste, SIGNAL(triggered()), this, SLOT(editPaste()) );
	addAction( actionSelectAll );				connect( actionSelectAll, SIGNAL(triggered()), this, SLOT(selectAll()) );
	addAction( actionSplitCurrentClip );		connect( actionSplitCurrentClip, SIGNAL(triggered()), timeline, SLOT(splitCurrentClip()) );

	connect( actionProjectSettings, SIGNAL(triggered()), this, SLOT(menuProjectSettings()) );
	connect( actionMoveMulti, SIGNAL(triggered()), this, SLOT(moveMulti()) );
	// the mouse gestures of the timeline, written where the shortcuts are
	actionMoveMulti->setText( actionMoveMulti->text() + "\t" + tr("Shift+drag") );
	QAction *moveAll = new QAction( tr("Move the tail of all tracks") + "\t" + tr("Ctrl+Shift+drag"), this );
	QAction *moveFree = new QAction( tr("Move without snapping") + "\t" + tr("Ctrl+drag"), this );
	connect( moveAll, SIGNAL(triggered()), this, SLOT(moveMulti()) );
	connect( moveFree, SIGNAL(triggered()), this, SLOT(moveMulti()) );
	QAction *next = menuTimeline->actions().value( menuTimeline->actions().indexOf( actionMoveMulti ) + 1 );
	QAction *trim = new QAction( tr("Trim, the following clips follow") + "\t" + tr("Shift+drag an edge"), this );
	QAction *trimAll = new QAction( tr("Trim, on all tracks") + "\t" + tr("Ctrl+Shift+drag an edge"), this );
	// the keys are handled by keyPressEvent: these are no shortcuts
	QAction *del = new QAction( tr("Delete") + "\t" + tr("Del"), this );
	QAction *ripple = new QAction( tr("Delete and close the gap") + "\t" + tr("Shift+Del"), this );
	QAction *rippleAll = new QAction( tr("Delete and close the gap on all tracks") + "\t" + tr("Ctrl+Shift+Del"), this );
	connect( del, &QAction::triggered, [this](){ timeline->deleteClips( false, false ); } );
	connect( ripple, &QAction::triggered, [this](){ timeline->deleteClips( true, false ); } );
	connect( rippleAll, &QAction::triggered, [this](){ timeline->deleteClips( true, true ); } );
	connect( trim, &QAction::triggered, [this](){ QMessageBox::information(this, tr("Advice"), tr("Hold down the SHIFT key before dragging an edge of a clip to move the following clips with it.\nHold down CTRL and SHIFT to do it on all tracks.")); } );
	connect( trimAll, &QAction::triggered, trim, &QAction::trigger );
	QAction *addTransitionAction = new QAction( tr("Add a transition...") + "\t" + tr("Ctrl+T"), this );
	addTransitionAction->setStatusTip( tr("Between the clips selected which follow each other, or on the cut at the playhead") );
	connect( addTransitionAction, &QAction::triggered, [this](){ timeline->addTransition(); } );
	// the shortcut is not in the text of the action, so that the menu shows it as it shows the other gestures
	QShortcut *addTransitionKey = new QShortcut( QKeySequence( "Ctrl+T" ), this );
	connect( addTransitionKey, &QShortcut::activated, [this](){ timeline->addTransition(); } );
	menuTimeline->insertAction( next, addTransitionAction );
	// the sound or the picture of the selected clips, or of the active track
	QAction *muteSoundAction = new QAction( tr("Mute or unmute the sound") + "\t" + tr("M"), this );
	muteSoundAction->setStatusTip( tr("Of the selected clips, or of the active track if no clip is selected") );
	connect( muteSoundAction, &QAction::triggered, [this](){ timeline->toggleMute( false ); } );
	QAction *mutePictureAction = new QAction( tr("Mute or unmute the picture") + "\t" + tr("Shift+M"), this );
	mutePictureAction->setStatusTip( tr("Of the selected clips, or of the active track if no clip is selected") );
	connect( mutePictureAction, &QAction::triggered, [this](){ timeline->toggleMute( true ); } );
	new QShortcut( QKeySequence( "M" ), this, SLOT(muteSound()) );
	new QShortcut( QKeySequence( "Shift+M" ), this, SLOT(mutePicture()) );
	menuTimeline->insertAction( next, muteSoundAction );
	menuTimeline->insertAction( next, mutePictureAction );
	menuTimeline->insertAction( next, moveAll );
	menuTimeline->insertAction( next, moveFree );
	menuTimeline->insertAction( next, trim );
	menuTimeline->insertAction( next, trimAll );
	QAction *roll = new QAction( tr("Roll the cut between two clips") + "\t" + tr("Alt+drag an edge"), this );
	QAction *slip = new QAction( tr("Slip the content of a clip") + "\t" + tr("Alt+drag"), this );
	connect( roll, &QAction::triggered, [this](){ QMessageBox::information(this, tr("Advice"), tr("Hold down the ALT key and drag the edge shared by two clips to move the cut between them.\nHold down the ALT key and drag a clip to show another part of its file.")); } );
	connect( slip, &QAction::triggered, roll, &QAction::trigger );
	menuTimeline->insertAction( next, roll );
	menuTimeline->insertAction( next, slip );
	menuTimeline->insertSeparator( next );
	QAction *taller = new QAction( tr("Higher tracks") + "\t" + tr("Ctrl+Shift+wheel"), this );
	QAction *lower = new QAction( tr("Lower tracks"), this );
	QAction *usual = new QAction( tr("Default track height"), this );
	connect( taller, &QAction::triggered, [this](){ timeline->setTrackHeight( trackHeight() + 12 ); } );
	connect( lower, &QAction::triggered, [this](){ timeline->setTrackHeight( trackHeight() - 12 ); } );
	connect( usual, &QAction::triggered, [this](){ timeline->setTrackHeight( TRACKHEIGHTDEFAULT ); } );
	newTimelineAction = new QAction( tr("New timeline"), this );
	duplicateTimelineAction = new QAction( tr("Duplicate the timeline"), this );
	renameTimelineAction = new QAction( tr("Rename the timeline..."), this );
	deleteTimelineAction = new QAction( tr("Delete the timeline"), this );
	connect( newTimelineAction, &QAction::triggered, this, &TopWindow::newTimeline );
	connect( duplicateTimelineAction, &QAction::triggered, this, [this](){ duplicateTimeline(); } );
	connect( renameTimelineAction, &QAction::triggered, this, [this](){ renameTimeline(); } );
	connect( deleteTimelineAction, &QAction::triggered, this, [this](){ deleteTimeline(); } );
	menuTimeline->insertAction( next, newTimelineAction );
	menuTimeline->insertAction( next, duplicateTimelineAction );
	menuTimeline->insertAction( next, renameTimelineAction );
	menuTimeline->insertAction( next, deleteTimelineAction );
	insertTimelineMenu = new QMenu( tr("Insert a timeline"), this );
	connect( insertTimelineMenu, &QMenu::aboutToShow, this, [this](){
		insertTimelineMenu->clear();
		for ( int i = 0; i < sampler->getSceneList().count(); ++i ) {
			if ( i == sampler->timelineIndex() )
				continue;
			insertTimelineMenu->addAction( timelineName( i ), this, [this, i](){ insertTimeline( i ); } );
		}
	} );
	menuTimeline->insertMenu( next, insertTimelineMenu );
	openClipTimelineAction = new QAction( tr("Open the timeline of the clip"), this );
	openClipTimelineAction->setEnabled( false );
	connect( openClipTimelineAction, &QAction::triggered, this, &TopWindow::openClipTimeline );
	connect( timeline, &Timeline::clipSelected, this, [this]( ClipViewItem *cv ){
		openClipTimelineAction->setEnabled( cv && cv->getClip()->getSource()->getTimeline() );
	} );
	menuTimeline->insertAction( next, openClipTimelineAction );
	menuTimeline->insertSeparator( next );
	menuTimeline->insertAction( next, taller );
	menuTimeline->insertAction( next, lower );
	menuTimeline->insertAction( next, usual );
	menuTimeline->insertSeparator( next );
	menuTimeline->insertAction( next, del );
	menuTimeline->insertAction( next, ripple );
	menuTimeline->insertAction( next, rippleAll );
	menuTimeline->insertSeparator( next );
	QAction *insert = new QAction( tr("Insert the source at the playhead"), this );
	QAction *insertAll = new QAction( tr("Insert the source, pushing all tracks"), this );
	QAction *overwrite = new QAction( tr("Overwrite with the source at the playhead"), this );
	insert->setShortcut( QKeySequence( Qt::Key_Comma ) );
	insertAll->setShortcut( QKeySequence( Qt::CTRL + Qt::Key_Comma ) );
	overwrite->setShortcut( QKeySequence( Qt::Key_Semicolon ) );
	connect( insert, &QAction::triggered, [this](){ placeSource( false, false ); } );
	connect( insertAll, &QAction::triggered, [this](){ placeSource( false, true ); } );
	connect( overwrite, &QAction::triggered, [this](){ placeSource( true, false ); } );
	foreach ( QAction *action, QList<QAction*>() << insert << insertAll << overwrite ) {
		addAction( action );
		menuTimeline->insertAction( next, action );
	}
	menuTimeline->insertSeparator( next );
	// the keys are the ones of the buttons under the player: these are no shortcuts
	QAction *zoneStart = new QAction( tr("Start of the zone at the playhead") + "\t" + "I", this );
	QAction *zoneEnd = new QAction( tr("End of the zone at the playhead") + "\t" + "O", this );
	connect( zoneStart, SIGNAL(triggered()), this, SLOT(markZoneStart()) );
	connect( zoneEnd, SIGNAL(triggered()), this, SLOT(markZoneEnd()) );
	connect( clearZoneAction, &QAction::triggered, [this](){ timeline->clearZone(); } );
	menuTimeline->insertAction( next, zoneStart );
	menuTimeline->insertAction( next, zoneEnd );
	menuTimeline->insertAction( next, clearZoneAction );
	connect( actionSaveImage, SIGNAL(triggered()), vw, SLOT(shot()) );

	// video scopes beside the player, hidden until asked for
	scopePanel = new ScopePanel( vw, sampler->getMetronom()->getAudioMeter() );
	timelineSplitter->addWidget( scopePanel );
	timelineSplitter->setCollapsible( timelineSplitter->indexOf( scopePanel ), false );
	timelineSplitter->setStretchFactor( timelineSplitter->indexOf( scopePanel ), 0 );
	scopePanel->hide();
	connect( vw, SIGNAL(frameShown(Frame*)), scopePanel, SLOT(frameChanged()) );
	scopeAction = new QAction( tr("Scopes"), this );
	scopeAction->setCheckable( true );
	scopeAction->setShortcut( QKeySequence( "Ctrl+H" ) );
	connect( scopeAction, SIGNAL(toggled(bool)), scopePanel, SLOT(setVisible(bool)) );
	menuPlayer->addAction( scopeAction );
	addAction( scopeAction );
	scrubAction = new QAction( tr("Sound while moving the playhead"), this );
	scrubAction->setCheckable( true );
	scrubAction->setChecked( true );
	connect( scrubAction, &QAction::toggled, [this]( bool b ){ sampler->getMetronom()->setScrubSound( b ); } );
	scrubAction->setShortcut( QKeySequence( "Ctrl+M" ) );
	// said on the picture, the menu being closed
	connect( scrubAction, &QAction::triggered, [this]( bool b ){
		vw->showOSDMessage( b ? tr("Sound while moving the playhead: on") : tr("Sound while moving the playhead: off"), 2 );
	} );
	menuPlayer->addAction( scrubAction );
	addAction( scrubAction );
	QMenu *meterMenu = menuPlayer->addMenu( tr("Level meter colors") );
	QActionGroup *meterColors = new QActionGroup( this );
	const QString meterNames[] = { tr("Ice to fire"), tr("Natural"), tr("Amber") };
	for ( int i = 0; i < 3; ++i ) {
		meterColorActions[i] = meterMenu->addAction( meterNames[i] );
		meterColorActions[i]->setCheckable( true );
		meterColorActions[i]->setActionGroup( meterColors );
		connect( meterColorActions[i], &QAction::triggered, [this, i]() { vuMeter->setPalette( i ); } );
	}
	meterColorActions[0]->setChecked( true );
	connect( actionRenderToFile, SIGNAL(triggered()), this, SLOT(renderDialog()) );

	clipboard = new ClipBoard(actionCopy, actionCut, actionPaste);
	connect( timeline, SIGNAL(clipSelected(ClipViewItem*)), clipboard, SLOT(clipSelected(ClipViewItem*)) );

	QAction *act = undoGroup.createUndoAction(this);
	act->setIcon( QIcon(":/toolbar/icons/edit-undo.png") );
	act->setShortcut(QKeySequence(QKeySequence::Undo));
	undoToolButton->setDefaultAction( act );
	menuTimeline->insertAction( actionCopy, act );
	act = undoGroup.createRedoAction(this);
	act->setIcon( QIcon(":/toolbar/icons/edit-redo.png") );
	act->setShortcut(QKeySequence(QKeySequence::Redo));
	redoToolButton->setDefaultAction( act );
	menuTimeline->insertAction( actionCopy, act );
	menuTimeline->insertSeparator( actionCopy );
	filmstripAction = new QAction( tr("Thumbnails along the clips"), this );
	filmstripAction->setCheckable( true );
	filmstripAction->setChecked( true );
	connect( filmstripAction, SIGNAL(toggled(bool)), this, SLOT(showFilmstrip(bool)) );
	menuTimeline->addAction( filmstripAction );
	waveformAction = new QAction( tr("Audio waveforms"), this );
	waveformAction->setCheckable( true );
	waveformAction->setChecked( true );
	connect( waveformAction, SIGNAL(toggled(bool)), this, SLOT(showWaveforms(bool)) );
	menuTimeline->addAction( waveformAction );

	new QShortcut( QKeySequence( "Ctrl+Shift+M" ), this, SLOT(showMemoryInfo()) );
	new QShortcut( QKeySequence( "Space" ), this, SLOT(videoPlayPause()) );

	showTimeline();

	appConfig.beginGroup("MainWindowGeometry");
	restoreGeometry( appConfig.value("mainWindow").toByteArray() );
	// the scopes shown, "0,2" for the histogram and the parade; one of the first versions kept a single type
	{
		QList<int> shown;
		foreach ( QString s, appConfig.value("scopeTypes").toString().split( ',', Qt::SkipEmptyParts ) )
			shown << s.toInt();
		if ( shown.isEmpty() )
			shown << appConfig.value("scopeType").toInt();
		scopePanel->setTypes( shown );
	}
	scopeAction->setChecked( appConfig.value("scopesVisible").toBool() );
	scrubAction->setChecked( appConfig.value("scrubSound", true).toBool() );
	{
		int colors = qBound( 0, appConfig.value("meterColors", 0).toInt(), 2 );
		meterColorActions[colors]->setChecked( true );
		vuMeter->setPalette( colors );
	}
	waveformAction->setChecked( appConfig.value("waveforms", true).toBool() );
	filmstripAction->setChecked( appConfig.value("filmstrip", true).toBool() );
	timeline->setTrackHeight( appConfig.value("trackHeight", TRACKHEIGHTDEFAULT).toInt() );
	videoSplitter->restoreState( appConfig.value("videoSplitter").toByteArray() );
	timelineSplitter->restoreState( appConfig.value("timelineSplitter").toByteArray() );
	//sourcePage->getSplitter()->restoreState( appConfig.value("sourceSplitter").toByteArray() );
	fxPage->getVideoSplitter()->restoreState( appConfig.value("fxVideoSplitter").toByteArray() );
	fxPage->getVideoGraphSplitter()->restoreState( appConfig.value("fxVideoGraphSplitter").toByteArray() );
	fxPage->getAudioSplitter()->restoreState( appConfig.value("fxAudioSplitter").toByteArray() );
	fxPage->getAudioGraphSplitter()->restoreState( appConfig.value("fxAudioGraphSplitter").toByteArray() );
	appConfig.endGroup();
	appConfig.beginGroup("Paths");
	openSourcesCurrentDir = appConfig.value("openSourcesCurrentDir").toString();
	openProjectCurrentDir = appConfig.value("openProjectCurrentDir").toString();
	appConfig.endGroup();

	// the options are saved as they change, not only when the window is closed
	savedSettings = currentSettings();
	QTimer *settingsTimer = new QTimer( this );
	connect( settingsTimer, &QTimer::timeout, this, &TopWindow::saveSettings );
	settingsTimer->start( 2000 );

	QDir dir = QDir::home();
	dir.cd(MACHINTRUC_DIR);
	QString backup = dir.filePath(AUTORECOVERY);
	bool backupFound = false;
	if (QFile::exists(backup)) {
		QFileInfo info(backup);
		QDateTime lastModified = info.lastModified();
		if (lastModified.secsTo(QDateTime::currentDateTime()) <= 3600 * 24) {
			QTimer::singleShot(1, this, SLOT(loadBackup()));
			backupFound = true;
		}
	}
	// a recovery has the last word: it is what was being done
	if ( !backupFound && reopenAction->isChecked() ) {
		foreach ( const QString &path, appConfig.value( RECENTPROJECTS ).toStringList() ) {
			if ( QFileInfo( path ).exists() ) {
				QTimer::singleShot( 1, this, [this, path](){ openProjectFile( path ); } );
				break;
			}
		}
	}

	connect(&backupTimer, SIGNAL(timeout()), this, SLOT(doBackup()));
	backupTimer.start(300000);
}



void TopWindow::selectAll()
{
	if ( timelineStackedWidget->currentIndex() == 0 )
		timeline->selectAll();
}



void TopWindow::filterCopy(QList< QSharedPointer<Filter> > filters, bool audio)
{
	clipboard->copyFilters(filters, audio);
}



void TopWindow::editPaste()
{
	if ( timelineStackedWidget->currentIndex() == 0 )
		timeline->editPaste(clipboard);
}



void TopWindow::editCopy()
{
	if ( timelineStackedWidget->currentIndex() == 0 )
		timeline->editCopy(clipboard);
}



void TopWindow::editCut()
{
	if ( timelineStackedWidget->currentIndex() == 0 )
		timeline->editCut(clipboard);
}



void TopWindow::moveMulti()
{
	QMessageBox::information(this, tr("Advice"),
							 tr("Hold down the SHIFT key before dragging a clip to also move all the clips on its right side.\nHold down CTRL and SHIFT to do it on all tracks.\nHold down CTRL alone to move without snapping."));
}



QByteArray TopWindow::projectState()
{
	ProjectFile xml;
	return xml.content( sourcePage->getAllSources(false), sampler );
}



// Compares with what has been saved: the undo stack does not know about every
// change (sources, their filters, project settings).
bool TopWindow::isProjectModified()
{
	// half loaded: saving it would lose the rest
	if ( projectLoader )
		return false;
	// nothing to lose
	if ( currentProjectFile.isEmpty() && sampler->isProjectEmpty() && sourcePage->getAllSources(false).isEmpty() )
		return false;

	return projectState() != savedState;
}



bool TopWindow::saveAndContinue() {
	if (isProjectModified()) {
		int ret = ask(this, tr("Unsaved changes"),
										tr("This project has been modified.\nDo you want to save your changes?"),
										QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
		if (ret == QMessageBox::Yes) {
			// nothing must be lost if saving is canceled or fails
			return saveProject();
		}
		else if (ret == QMessageBox::Cancel) {
			return false;
		}
	}
	return true;
}



void TopWindow::loadBackup()
{
	QDir dir = QDir::home();
	dir.cd(MACHINTRUC_DIR);
	QString backup = dir.filePath(AUTORECOVERY);
	QString backupFilename = "";

	loadingBackup = true;
	if (loadProject( backup, backupFilename )) {
		if (backupFilename != "") {
			QFileInfo fi( backupFilename );
			openProjectCurrentDir = fi.absolutePath();
			currentProjectFile = fi.absoluteFilePath();
		}

		QMessageBox msgBox;
		msgBox.setText( tr("Auto Recovery found and loaded.") );
		msgBox.exec();
	}
	else {
		QMessageBox msgBox;
		msgBox.setText( tr("Auto Recovery failed.\nThe file seems corrupted.") );
		msgBox.exec();
	}
}



void TopWindow::doBackup()
{
	// do not replace the backup with a half loaded project
	if ( projectLoader )
		return;

	QDir dir = QDir::home();
	if ( !dir.cd( MACHINTRUC_DIR ) ) {
		if ( !dir.mkdir( MACHINTRUC_DIR ) ) {
			qDebug() << "Can't create" << MACHINTRUC_DIR << "directory.";
			return;
		}
		if ( !dir.cd( MACHINTRUC_DIR ) ) {
			qDebug() << "Can't enter" << MACHINTRUC_DIR << "directory.";
			return;
		}
	}

	ProjectFile xml;
	QList<Source*> sources = sourcePage->getAllSources(false);
	if (sources.count() || !sampler->isProjectEmpty()) {
		xml.saveProject( sources, sampler, dir.filePath(AUTORECOVERY), currentProjectFile );
	}
}



void TopWindow::removeBackup()
{
	QDir dir = QDir::home();
	dir.cd(MACHINTRUC_DIR);
	QFile::remove(dir.filePath(AUTORECOVERY));
}



bool TopWindow::ignoreBackgroundJobsRunning()
{
	if ( StabilizeCollection::getGlobalInstance()->hasRunningJobs() ) {
		int ret = ask(this, tr("Running jobs"),
										tr("Some clips may not be stabilized yet.\nContinue anyway?"),
										QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
		if (ret == QMessageBox::No) {
			return false;
		}
	}
	return true;
}



void TopWindow::showFilmstrip( bool b )
{
	ClipViewItem::showFilmstrip = b;
	timeline->update();
}



void TopWindow::showWaveforms( bool b )
{
	ClipViewItem::showWaveforms = b;
	timeline->update();
}



void TopWindow::closeEvent( QCloseEvent *event )
{
	if (!ignoreBackgroundJobsRunning() || !saveAndContinue()) {
		event->ignore();
		return;
	}

	// all of them, the window which closes has the last word
	savedSettings.clear();
	saveSettings();

	removeBackup();
}



QVariantMap TopWindow::currentSettings() const
{
	QStringList shown;
	foreach ( int t, scopePanel->types() )
		shown << QString::number( t );

	QVariantMap map;
	const QString window = "MainWindowGeometry/", paths = "Paths/";
	map[window + "mainWindow"] = saveGeometry();
	map[window + "scopeTypes"] = shown.join( "," );
	map[window + "scopesVisible"] = scopeAction->isChecked();
	map[window + "scrubSound"] = scrubAction->isChecked();
	map[window + "meterColors"] = vuMeter->palette();
	map[window + "waveforms"] = waveformAction->isChecked();
	map[window + "filmstrip"] = filmstripAction->isChecked();
	map[window + "trackHeight"] = trackHeight();
	map[window + "videoSplitter"] = videoSplitter->saveState();
	map[window + "timelineSplitter"] = timelineSplitter->saveState();
	//map[window + "sourceSplitter"] = sourcePage->getSplitter()->saveState();
	map[window + "fxVideoSplitter"] = fxPage->getVideoSplitter()->saveState();
	map[window + "fxVideoGraphSplitter"] = fxPage->getVideoGraphSplitter()->saveState();
	map[window + "fxAudioSplitter"] = fxPage->getAudioSplitter()->saveState();
	map[window + "fxAudioGraphSplitter"] = fxPage->getAudioGraphSplitter()->saveState();
	map[paths + "openSourcesCurrentDir"] = openSourcesCurrentDir;
	map[paths + "openProjectCurrentDir"] = openProjectCurrentDir;
	return map;
}



void TopWindow::saveSettings()
{
	QVariantMap map = currentSettings();
	// only what has changed here, not to undo what another window has written
	for ( auto it = map.constBegin(); it != map.constEnd(); ++it ) {
		if ( !savedSettings.contains( it.key() ) || savedSettings.value( it.key() ) != it.value() )
			appConfig.setValue( it.key(), it.value() );
	}
	savedSettings = map;
}



bool TopWindow::eventFilter( QObject *object, QEvent *event )
{
	if ( event->type() == QEvent::MouseButtonPress && object->isWidgetType() ) {
		QWidget *widget = static_cast<QWidget*>(object);
		if ( fxPage->isEffectsArea( widget ) ) {
			fxPage->setHasKeys( true );
			leaveDemo();
		}
		else if ( timelineStackedWidget == widget || timelineStackedWidget->isAncestorOf( widget ) ) {
			fxPage->setHasKeys( false );
			leaveDemo();
			// a click on the clips and the tracks is about the timeline: it is what the player is to show
			if ( static_cast<QMouseEvent*>( event )->button() == Qt::LeftButton
				&& (widget == timelineView->viewport() || timelineView->viewport()->isAncestorOf( widget )) )
				showTimelineInPlayer();
		}
	}
	return QMainWindow::eventFilter( object, event );
}



void TopWindow::keyPressEvent( QKeyEvent *event )
{
	// not a shortcut: the animation editor and the text fields have their own use of it
	// not while dragging: the clip under the mouse would be gone
	if ( event->key() == Qt::Key_Delete && timelineStackedWidget->currentIndex() == 0
		&& !(QApplication::mouseButtons() & Qt::LeftButton) ) {
		// after a click in the effects of the clip or their settings, never a clip
		if ( !(event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier)) && fxPage->hasKeys()
			&& stackedWidget->currentWidget() == fxPage ) {
			fxPage->deleteSelected();
			return;
		}
		timeline->deleteClips( event->modifiers() & Qt::ShiftModifier,
			(event->modifiers() & Qt::ShiftModifier) && (event->modifiers() & Qt::ControlModifier) );
		return;
	}
	if ( event->key() == Qt::Key_Control )
		vw->controlKeyPressed( true );
	QMainWindow::keyPressEvent( event );
}



void TopWindow::keyReleaseEvent( QKeyEvent *event )
{
	if ( event->key() == Qt::Key_Control )
		vw->controlKeyPressed( false );
	QMainWindow::keyPressEvent( event );
}



void TopWindow::zoomIn()
{
	if ( timelineStackedWidget->currentIndex() == 0 )
		timeline->zoomInOut( true );
}



void TopWindow::zoomOut()
{
	if ( timelineStackedWidget->currentIndex() == 0 )
		timeline->zoomInOut( false );
}



void TopWindow::showMemoryInfo()
{
	MemDialog *d = new MemDialog( this );
	d->setModal( false );
	d->show();
}



void TopWindow::renderDialog()
{
	if ( !sampler->currentTimelineSceneDuration() ) {
		QMessageBox::warning( this, tr("Sorry"), tr("The timeline is empty.") );
		return;
	}

	if ( !ignoreBackgroundJobsRunning() ) {
		return;
	}

	// without their analysis, these effects would be missing from the export
	if ( sampler->requestAudioAnalyses() > 0 ) {
		int ret = ask(this, tr("Running jobs"),
										tr("The sound of some clips is still being analyzed.\nContinue anyway?"),
										QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
		if (ret == QMessageBox::No) {
			return;
		}
	}

	double playhead = 0;
	Frame *f = sampler->getMetronom()->getLastFrame();
	if ( f && !sampler->previewMode() )
		playhead = f->pts();
	else
		playhead = sampler->timelinePTS();

	RenderingDialog *dlg = new RenderingDialog( this,
								sampler->getCurrentScene()->getProfile(),
								playhead,
								sampler->currentTimelineSceneDuration(),
								&sampler->getMetronom()->audioFrames,
								&sampler->getMetronom()->encodeVideoFrames );

	QStringList sources;
	foreach ( Source *source, sourcePage->getAllSources( false ) )
		sources << source->getFileName();
	dlg->setSourceFiles( sources );

	double zoneStart, zoneEnd;
	if ( timeline->getZone( zoneStart, zoneEnd ) )
		dlg->setZone( zoneStart, zoneEnd );

	connect( dlg, SIGNAL(renderStarted(double, QSize)), this, SLOT(renderStart(double, QSize)) );
	connect( dlg, SIGNAL(renderFinished(double)), this, SLOT(renderFinished(double)) );
	connect( dlg, SIGNAL(showFrame(Frame*)), vw, SLOT(showFrame(Frame*)) );
	connect( this, SIGNAL(timelineReadyForEncode()), dlg, SLOT(timelineReady()) );
	connect( sampler->getMetronom(), SIGNAL(renderEnded()), dlg, SLOT(timelineEnded()) );
	dlg->exec();
	delete dlg;
}

void TopWindow::renderStart( double startPts, QSize out )
{
	playPause( false );
	sampler->setOutputResize(out);
	timelineSeek( startPts );
	vw->clear();
	sampler->getMetronom()->setRenderMode( true );
	playPause( true );
	emit timelineReadyForEncode();
}

void TopWindow::renderFinished( double pts )
{
	playPause( false );
	timelineSeek( pts );
	sampler->getMetronom()->setRenderMode( false );
	sampler->setOutputResize(QSize(0, 0));
	timelineSeek( pts );
}



void TopWindow::trackRequest( bool rm, int index )
{
	if ( rm ) {
		if ( !sampler->trackRequest( rm, index ) ) {
			QMessageBox::warning( this, tr("Error"), tr("Only empty track can be deleted.") );
		}
		else {
			timeline->trackRemoved( index );
		}
	}
	else {
		if ( !sampler->trackRequest( rm, index ) ) {
			QMessageBox::warning( this, tr("Error"), tr("Track could not be added.") );
		}
		else {
			timeline->trackAdded( index );
		}
	}
}



void TopWindow::timelineTrackAddRemove( int index, bool remove )
{
	sampler->trackRequest( remove, index );
}



QList<Source*> TopWindow::getAllSources()
{
	return sourcePage->getAllSources();
}



QList<Source*> TopWindow::getBuiltinSources()
{
	// with the ones showing the timelines, which the clips name as the others
	QList<Source*> list = sourcePage->getBuiltinSources();
	foreach ( Scene *scene, sampler->getSceneList() )
		list.append( scene->source() );
	return list;
}



void TopWindow::clipAddedToTimeline( Profile prof )
{
	tempProfile = prof;
	QTimer::singleShot( 1, this, SLOT(projectSettingsAfterDrop()) );
}



// the drop which brings the first clip is not over until the drag has returned
void TopWindow::projectSettingsAfterDrop()
{
	if ( AppDrag::running() ) {
		QTimer::singleShot( 20, this, SLOT(projectSettingsAfterDrop()) );
		return;
	}
	projectSettings();
}



void TopWindow::newProject()
{
	leaveDemo( false );
	if ( openSourcesCounter != 0 ) {
		QMessageBox msgBox;
		msgBox.setText( tr("Files are being loaded.\nWait until the operation has completed.") );
		msgBox.exec();
		return;
	}

	if (!saveAndContinue()) {
		return;
	}

	tempProfile = Profile();
	showProjectClipsPage();
	sampler->newProject( tempProfile );
	fxPage->setHasKeys( false );
	showTimeline();
	sourcePage->clearAllSources();
	updateInOutPoints();
	timelineSeek( 0 );
	QTimer::singleShot( VIDEOCLEARDELAY, vw, SLOT(clear()) );
	currentProjectFile = "";
	clearUndo();
	clipboard->reset();
}



void TopWindow::menuProjectSettings()
{
	tempProfile = sampler->getCurrentScene()->getProfile();
	int warn = WARNNO;
	if ( !sampler->isProjectEmpty() )
		warn = WARNCHANGE;
	projectSettings( warn );
}



void TopWindow::projectSettings( int warn )
{
	ProjectProfileDialog dlg( this, tempProfile, warn );
	dlg.exec();
	if ( dlg.result() == QDialog::Accepted ) {
		// the keys of the animations go to the frames of the new rate: ask before when some of them move
		// (a rate which has the frames of the old one, 25 to 50 images per second, moves nothing)
		Profile newProfile = dlg.getCurrentProfile();
		int moved, merged;
		sampler->animationKeysToAlign( newProfile, moved, merged );
		if ( moved + merged > 0 ) {
			QString text = tr("The new frame rate moves %1 animation key(s) to the nearest frame.").arg( moved );
			if ( merged > 0 )
				text += "\n" + tr("%1 key(s) fall on the same frame as another one and are merged with it.").arg( merged );
			text += "\n\n" + tr("Continue?");
			if ( ask( this, tr("Animations"), text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No ) != QMessageBox::Yes )
				return;
		}

		if (warn == WARNCHANGE) {
			if (!saveAndContinue()) {
				return;
			}
			clearUndo();
		}

		// the animation editor shows keys which are about to change
		if ( timelineStackedWidget->currentIndex() == 1 )
			animEditor->closeEditor();

		if ( !sampler->setProfile( newProfile ) )
			QMessageBox::warning( this, tr("Error"), tr("Somme errors occured while changing profile.\nCheck clips alignment.") );
		showTimeline();

	}
}



void TopWindow::editAnimation( FilterWidget* f, ParameterWidget *pw, Parameter *p )
{
	timelineStackedWidget->setCurrentIndex( 1 );
	animEditor->setFrameDuration( sampler->getCurrentScene()->getProfile().getVideoFrameDuration() );
	animEditor->setCurrentParam( f, pw, p );
}



void TopWindow::quitEditor()
{
	hintBar->setContext( HintBar::NONE );
	timelineStackedWidget->setCurrentIndex( 0 );
}



void TopWindow::hideAnimEditor( int )
{
	if ( timelineStackedWidget->currentIndex() != 0 ) {
		animEditor->setCurrentParam( NULL, NULL, NULL );
		timelineStackedWidget->setCurrentIndex( 0 );
	}
}



void TopWindow::modeSwitched()
{
	if ( sourcePage->hasActiveSource() )
		sampler->setSource( sourcePage->sourceActiveSource(), sourcePage->currentPtsActiveSource() );
}



void TopWindow::showDemo( QString identifier, QString name )
{
	QList< QSharedPointer<GLFilter> > filters = demoFilters( identifier );
	QList<PreviewSound> sounds;
	double length = DEMOLENGTH;
	SoundDemo sound;
	if ( soundDemo( identifier, sound ) ) {
		PreviewSound voice = { demoSound( sound.voice ), QList< QSharedPointer<AudioFilter> >() };
		if ( voice.source )
			sounds << voice;
		if ( !sound.music.isEmpty() ) {
			PreviewSound music = { demoSound( sound.music ), QList< QSharedPointer<AudioFilter> >() };
			if ( music.source )
				sounds << music;
		}
		if ( sounds.count() == (sound.music.isEmpty() ? 1 : 2) ) {
			sounds.last().filters = sound.filters;
			filters = soundDemoTexts( tr("Without the effect"), tr("With: %1").arg( name ), sound.part );
			length = 2 * sound.part;
		}
		else
			sounds.clear();
	}
	// a still picture saying so for the effects without a demonstration
	bool still = filters.isEmpty();
	if ( still )
		filters = noDemoFilters( tr("No demonstration\nfor %1").arg( name ) );

	if ( !demoPicture() )
		return;

	demoName = name;
	demoMessage = tr("Demonstration: %1").arg( name );
	startDemo( demoSource, filters, sounds, length, still );
}



// the picture the effects are shown on
Source* TopWindow::demoPicture()
{
	if ( !demoSource ) {
		InputImage input;
		Profile profile;
		if ( !input.probe( DEMOPICTURE, &profile ) )
			return NULL;
		profile.setStreamDuration( DEMOLENGTH );
		// never released: kept for the next demonstrations
		demoSource = new Source( InputBase::IMAGE, DEMOPICTURE, profile );
	}
	return demoSource;
}



void TopWindow::showTransitionDemo( QString identifier, QString name, bool video )
{
	if ( !demoSource ) {
		InputImage input;
		Profile profile;
		if ( !input.probe( DEMOPICTURE, &profile ) )
			return;
		profile.setStreamDuration( DEMOLENGTH );
		demoSource = new Source( InputBase::IMAGE, DEMOPICTURE, profile );
	}
	if ( !video ) {
		// a sound transition needs two sounds: not shown yet
		demoName = name;
		startDemo( demoSource, noDemoFilters( tr("No demonstration\nfor %1").arg( name ) ), QList<PreviewSound>(), DEMOLENGTH, true );
		return;
	}
	if ( !demoSourceB ) {
		// the same picture turned over, to see what comes and what goes
		QString path = QDir::temp().filePath( "machintruc_demo_transition.jpg" );
		if ( !QImage( DEMOPICTURE ).mirrored( true, true ).save( path, "JPG", 95 ) )
			return;
		InputImage input;
		Profile profile;
		if ( !input.probe( path, &profile ) )
			return;
		profile.setStreamDuration( DEMOLENGTH );
		demoSourceB = new Source( InputBase::IMAGE, path, profile );
	}
	demoName = name;
	demoMessage = tr("Transition: %1").arg( name );
	if ( !demo ) {
		timelineBeforeDemo = switchButton->isChecked();
		switchButton->setChecked( false );
		demo = true;
	}
	demoLoop->setRunning( false );
	demoLength = DEMOLENGTH;
	demoLoop->setLength( DEMOLENGTH );
	sampler->setTransitionDemo( demoSource, demoSourceB, identifier, DEMOLENGTH, 1.5 * MICROSECOND );
	sampler->play( true );
	demoLoop->setRunning( true );
	demoLoop->restarted();
	updateInOutPoints();
}



void TopWindow::showPattern( Source *source )
{
	if ( !source )
		return;
	demoName = source->getDisplayName();
	demoMessage = tr("Pattern: %1").arg( demoName );
	// Not from the start: many patterns are still empty or alike then. A different
	// moment at each time, of those the pattern goes through when put in a long clip.
	double start = QRandomGenerator::global()->bounded( 5, 120 ) * MICROSECOND;
	// the length of a pattern put in the timeline
	startDemo( source, QList< QSharedPointer<GLFilter> >(), QList<PreviewSound>(), source->getTrimLength(), false, start );
}



QList< QSharedPointer<GLFilter> > TopWindow::presetFilters( int row, double position, double length, bool keepTiming )
{
	return sourcePage->presetAt( row ).createFilters( position, length, keepTiming );
}



void TopWindow::showPreset( int row )
{
	Preset preset = sourcePage->presetAt( row );
	// the effects of a video are shown on the picture of the demonstrations, as the other effects are
	Source *blank = preset.needsClip() ? demoPicture() : sourcePage->getPatternSource( preset.base );
	if ( !blank || preset.key.isEmpty() )
		return;
	double length = preset.length * MICROSECOND;
	QList< QSharedPointer<GLFilter> > filters = preset.createFilters( 0, length, true );
	if ( filters.isEmpty() )
		return;
	demoName = preset.displayName();
	demoMessage = tr("Compound effect: %1").arg( demoName );
	startDemo( blank, filters, QList<PreviewSound>(), length, false );
}



// the video effects of a clip, kept with a name and a category to be used again from the list of compound effects
void TopWindow::saveAsPreset( Clip *clip )
{
	if ( !clip || clip->videoFilters.count() == 0 )
		return;
	QDialog dialog( this );
	dialog.setWindowTitle( tr("Save as a compound effect") );
	QFormLayout *form = new QFormLayout( &dialog );
	QLineEdit *name = new QLineEdit( &dialog );
	name->setPlaceholderText( tr("Name of the compound effect") );
	form->addRow( tr("Name:"), name );
	// made on what the clip is made on: nothing for a video or a picture, which is where it will be put
	QString base;
	if ( clip->getSource()->getType() == InputBase::GLSL )
		base = clip->getSource()->getFileName();
	QComboBox *category = new QComboBox( &dialog );
	for ( int c = 0; c < Preset::CATEGORYCOUNT; ++c )
		category->addItem( Preset::categoryName( c ), c );
	category->setCurrentIndex( category->findData( base.isEmpty() ? (int)Preset::EFFECTS : base == Preset::blankBase() ? (int)Preset::TITLES : (int)Preset::BACKGROUNDS ) );
	form->addRow( tr("Category:"), category );
	QDialogButtonBox *buttons = new QDialogButtonBox( QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog );
	form->addRow( buttons );
	connect( buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept );
	connect( buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject );
	if ( dialog.exec() != QDialog::Accepted || name->text().simplified().isEmpty() )
		return;
	bool replace = false;
	if ( Preset::exists( name->text() ) ) {
		if ( QMessageBox::question( this, tr("Save as a compound effect"), tr("A compound effect of that name exists. Replace it?" ) ) != QMessageBox::Yes )
			return;
		replace = true;
	}
	// to the length of the clip, in tenths of seconds
	double length = qRound( clip->length() / MICROSECOND * 10.0 ) / 10.0;
	if ( Preset::save( name->text(), category->currentData().toInt(), length, clip->videoFilters.copy(), replace, base ).isEmpty() ) {
		QMessageBox::warning( this, tr("Save as a compound effect"), tr("The compound effect could not be saved.") );
		return;
	}
	sourcePage->populatePresets();
}



void TopWindow::startDemo( Source *source, const QList< QSharedPointer<GLFilter> > &filters,
	const QList<PreviewSound> &sounds, double length, bool still, double start )
{
	if ( !demo ) {
		timelineBeforeDemo = switchButton->isChecked();
		// to the preview, which then gets the picture
		switchButton->setChecked( false );
		demo = true;
	}
	demoLoop->setRunning( false );
	demoLength = length;
	demoLoop->setLength( length );
	sampler->setDemo( source, filters, sounds, length, start );
	if ( still ) {
		composerPaused( true );
		vw->showOSDMessage( "", 0 );
	}
	else {
		sampler->play( true );
		demoLoop->setRunning( true );
		demoLoop->restarted();
	}
	updateInOutPoints();
}



Source* TopWindow::demoSound( const QString &name )
{
	if ( demoSounds.contains( name ) )
		return demoSounds.value( name );

	Source *source = NULL;
	QString path = demoFile( name );
	InputFF input;
	Profile profile;
	if ( !path.isEmpty() && input.probe( path, &profile ) ) {
		source = new Source( InputBase::FFMPEG, path, profile );
		// some effects need measures of the whole file: started now
		AudioAnalysisCache::instance()->get( path );
	}
	demoSounds.insert( name, source );
	return source;
}



void TopWindow::leaveDemo( bool restore )
{
	if ( !demo )
		return;
	demo = false;
	demoLoop->setRunning( false );
	sampler->play( false );
	composerPaused( true );
	if ( !restore )
		return;
	vw->showOSDMessage( "", 0 );
	if ( !timelineBeforeDemo && sourcePage->hasActiveSource() )
		sampler->setSource( sourcePage->sourceActiveSource(), sourcePage->currentPtsActiveSource() );
	else
		switchButton->setChecked( true );
	updateInOutPoints();
}



void TopWindow::setInPoint()
{
	// I and O mark the zone of the timeline when the player shows it
	if ( switchButton->isChecked() ) {
		markZoneStart();
		return;
	}
	if ( demo || !sourcePage->hasActiveSource() )
		return;
	// times of the preview start at 0, as the in and out points
	sourcePage->sourceActiveSource()->setInPoint( sourcePage->currentPtsActiveSource() );
	updateInOutPoints();
}



void TopWindow::setOutPoint()
{
	if ( switchButton->isChecked() ) {
		markZoneEnd();
		return;
	}
	if ( demo || !sourcePage->hasActiveSource() )
		return;
	// the frame shown is the last one used
	double frame = sampler->previewFrameDuration();
	sourcePage->sourceActiveSource()->setOutPoint( sourcePage->currentPtsActiveSource() + frame, frame / 2 );
	updateInOutPoints();
}



void TopWindow::videoOverlayHovered( int flags )
{
	// only the crop handles are told
	if ( flags & FilterTransform::DIM )
		hintBar->setContext( HintBar::CROP );
	// not once the pointer has left the player
	else if ( hintBar->currentContext() == HintBar::CROP )
		hintBar->setContext( vw->property( "hintContext" ).toInt() );
}



void TopWindow::placeSource( bool overwrite, bool allTracks )
{
	if ( timelineStackedWidget->currentIndex() != 0 || (QApplication::mouseButtons() & Qt::LeftButton) )
		return;
	if ( !sourcePage->hasActiveSource() ) {
		vw->showOSDMessage( tr("Select a source first."), 3 );
		return;
	}

	QString error = timeline->placeSource( sourcePage->sourceActiveSource(), overwrite, allTracks );
	if ( !error.isEmpty() )
		vw->showOSDMessage( error, 3 );
}



void TopWindow::showMessage( const QString &text )
{
	vw->showOSDMessage( text, 2 );
}



static void setStatusAlert( QStatusBar *bar, bool alert )
{
	if ( bar->property( "alert" ).toBool() == alert )
		return;
	bar->setProperty( "alert", alert );
	bar->style()->unpolish( bar );
	bar->style()->polish( bar );
}



void TopWindow::showStatus( const QString &text )
{
	setStatusAlert( statusBar(), true );
	statusBar()->showMessage( text, 5000 );
}



void TopWindow::showInfo( const QString &text )
{
	setStatusAlert( statusBar(), false );
	statusBar()->showMessage( text, 5000 );
}



void TopWindow::movePlayhead( double pts )
{
	timeline->moveCursor( pts );
	if ( switchButton->isChecked() )
		timelineSeek( pts );
	else
		// the switch to the timeline steps back by one frame
		sampler->setTimelinePTS( pts + sampler->getCurrentScene()->getProfile().getVideoFrameDuration() );
}



void TopWindow::sourcePropertiesChanged( Source *source )
{
	// the preview is built again with the new properties
	if ( !switchButton->isChecked() && sourcePage->hasActiveSource() && sourcePage->sourceActiveSource() == source )
		sampler->setSource( source, sourcePage->currentPtsActiveSource() );
	timeline->refreshThumbs( source );
}



// the source shown by the player is dragged to the timeline, as from the list:
// only what is between its in and out points is put there
void TopWindow::dragFromPreview()
{
	if ( switchButton->isChecked() || !sourcePage->hasActiveSource() )
		return;
	AppDrag::exec( vw, sourcePage->activeSourceMimeData(), sourcePage->activeSourcePixmap() );
}



// the buttons and the marks of the seek bar
void TopWindow::updateInOutPoints()
{
	// the demonstration of an effect is not a source
	bool sourceShown = !switchButton->isChecked() && !demo && sourcePage->hasActiveSource();
	vw->setDraggable( sourceShown );

	// only while previewing a media file: a picture lasts as long as wanted
	bool preview = sourceShown && sourcePage->sourceActiveSource()->getType() == InputBase::FFMPEG;
	inButton->setEnabled( preview || switchButton->isChecked() );
	outButton->setEnabled( preview || switchButton->isChecked() );
	int context = HintBar::PLAYER;
	if ( sourceShown )
		context = preview ? HintBar::PREVIEW : HintBar::PICTURE;
	vw->setProperty( "hintContext", context );

	updateMonitorMode();

	Source *source = preview ? sourcePage->sourceActiveSource() : NULL;
	double start, end;
	bool zone = timeline->getZone( start, end );
	clearZoneAction->setEnabled( timeline->hasZoneBounds() );
	if ( switchButton->isChecked() && zone ) {
		double duration = sampler->currentTimelineSceneDuration();
		seekSlider->setMarkedRange( start / duration, end / duration );
	}
	else if ( source && source->isTrimmed() ) {
		double duration = source->getProfile().getStreamDuration();
		seekSlider->setMarkedRange( source->getInPoint() / duration, source->getOutPoint() / duration );
	}
	else
		seekSlider->setMarkedRange( -1, -1 );
}



// the frame on the edge of the picture and the badge in its corner tell what the player shows;
// the badge is only for a change, the demonstrations having their own message
void TopWindow::updateMonitorMode()
{
	QColor color;
	QString label;
	QString key = "none";
	if ( demo ) {
		color = MonitorSwitch::demoColor();
		key = "demo";
	}
	else if ( switchButton->isChecked() ) {
		color = MonitorSwitch::timelineColor();
		int index = sampler->timelineIndex();
		label = sampler->getSceneList().count() > 1 ? tr("Timeline: %1").arg( timelineName( index ) ) : tr("Timeline");
		key = "timeline" + QString::number( index ) + label;
	}
	else if ( sourcePage->hasActiveSource() ) {
		color = MonitorSwitch::sourceColor();
		label = tr("Source: %1").arg( sourcePage->sourceActiveSource()->getDisplayName() );
		key = "source" + label;
	}
	vw->setModeFrame( color );
	if ( key == monitorKey )
		return;
	monitorKey = key;
	vw->showModeBadge( label, color );
}



// what has just been done on the timeline is to be seen
void TopWindow::showTimelineInPlayer()
{
	leaveDemo();
	if ( !switchButton->isChecked() )
		switchButton->setChecked( true );
}



// the key of the keyboard for the switch of the player
void TopWindow::switchMonitor()
{
	// with no source there is nothing to go back to
	if ( switchButton->isChecked() && !sourcePage->hasActiveSource() )
		return;
	switchButton->toggle();
}



Source* TopWindow::getDroppedCut( int index, QString mime, QString filename, double &start, double &len, int *preset )
{
	if ( preset )
		*preset = -1;
	if ( mime != MIMETYPESOURCE )
		return NULL;
	if ( filename == "PRESET" ) {
		// a preset is a clip of its base (blank, a pattern), the length it was made for, with its effects; the ones
		// of a video have none: they are for a clip which is there
		Preset p = sourcePage->presetAt( index );
		if ( p.key.isEmpty() || p.needsClip() || !preset )
			return NULL;
		Source *source = sourcePage->getPatternSource( p.base );
		if ( !source )
			return NULL;
		*preset = index;
		start = source->getTrimStart();
		len = p.length * MICROSECOND;
		return source;
	}
	Source *source = sourcePage->getSource( index, filename );
	if ( !source )
		return NULL;
	start = source->getTrimStart();
	len = source->getTrimLength();
	return source;
}



QList<Source*> TopWindow:: getSelectedSources()
{
	return sourcePage->getSelectedSources();
}



// Both are asked for the playhead, as high as all the tracks: only the view
// along the time moves. QGraphicsView's own functions would also scroll up and
// down, one way then the other at each picture.
void TopWindow::ensureVisible( const QGraphicsItem *it )
{
	const int margin = 100;
	QRect item = timelineView->mapFromScene( it->sceneBoundingRect() ).boundingRect();
	int width = timelineView->viewport()->width();
	QScrollBar *bar = timelineView->horizontalScrollBar();
	if ( item.left() < margin )
		bar->setValue( bar->value() + item.left() - margin );
	else if ( item.right() > width - margin )
		bar->setValue( bar->value() + item.right() - (width - margin) );
}



void TopWindow::centerOn( const QGraphicsItem *it )
{
	QScrollBar *bar = timelineView->horizontalScrollBar();
	bar->setValue( qRound( it->sceneBoundingRect().center().x() - timelineView->viewport()->width() / 2.0 ) );
}



// back from the timeline to the source: the player shows it again, where it was
void TopWindow::showActiveSource()
{
	if ( demo ) {
		leaveDemo( false );
		if ( sourcePage->hasActiveSource() ) {
			sampler->setSource( sourcePage->sourceActiveSource(), sourcePage->currentPtsActiveSource() );
			updateInOutPoints();
			return;
		}
	}
	if ( switchButton->isChecked() && sourcePage->hasActiveSource() )
		switchButton->toggle();
}



void TopWindow::sourceActivated()
{
	if ( demo ) {
		leaveDemo( false );
		if ( sourcePage->hasActiveSource() ) {
			sampler->setSource( sourcePage->sourceActiveSource(), sourcePage->currentPtsActiveSource() );
			updateInOutPoints();
			return;
		}
	}
	if ( sourcePage->hasActiveSource() ) {
		if ( switchButton->isChecked() )
			switchButton->toggle();
		else
			sampler->setSource( sourcePage->sourceActiveSource(), sourcePage->currentPtsActiveSource() );
	}
	updateInOutPoints();
}



void TopWindow::showProjectClipsPage()
{
	stackedWidget->setCurrentIndex( 0 );
}

void TopWindow::showFxPage()
{
	stackedWidget->setCurrentIndex( 1 );
}

void TopWindow::showFxSettingsPage()
{
	stackedWidget->setCurrentIndex( 2 );
}


void TopWindow::currentFramePts( double d )
{
	if ( demo ) {
		demoLoop->shown( d );
	}
	else if ( !switchButton->isChecked() ) {
		if ( !sourcePage->hasActiveSource() )
			return;
		sourcePage->activeSourceSetCurrentPts( d );
	}
	else {
		emit setCursorPos( d, sampler->getMetronom()->isPlaying() );
	}

	if ( !seekSlider->isButtonDown() ) {
		d *= seekSlider->maximum() / sampler->currentSceneDuration();
		seekSlider->blockSignals( true );
		seekSlider->setValue( d );
		seekSlider->blockSignals( false );
	}
}



void TopWindow::composerPaused( bool b )
{
	// avoid toggled() to be emitted
	playToolButton->blockSignals( true );
	playToolButton->setChecked( !b );
	playToolButton->blockSignals( false );
	// an effect being edited shows its handles only in a picture drawn while paused
	if ( b && !demo && stackedWidget->currentIndex() == 1 )
		sampler->updateFrame();
}



void TopWindow::playPause( bool playing )
{
	if ( demo )
		demoLoop->setRunning( playing );
	sampler->play( playing );
}



void TopWindow::muteSound()
{
	timeline->toggleMute( false );
}



void TopWindow::mutePicture()
{
	timeline->toggleMute( true );
}



void TopWindow::videoPlayPause()
{
	playToolButton->toggle();
}



void TopWindow::playForward()
{
	if ( sampler->play( true ) )
		composerPaused( false );
	else
		playFaster();
}



void TopWindow::playBackward()
{
	if ( sampler->play( true, true ) )
		composerPaused( false );
	else
		playFaster();
}



void TopWindow::playFaster()
{
	sampler->getMetronom()->changeSpeed( 1 );
}



void TopWindow::playSlower()
{
	sampler->getMetronom()->changeSpeed( -1 );
}



void TopWindow::seekPrevious()
{
	sampler->wheelSeek( -1 );
}



void TopWindow::seekNext()
{
	sampler->wheelSeek( 1 );
}



void TopWindow::seekBackward()
{
	sampler->wheelSeek( -10 );
}



void TopWindow::seekForward()
{
	sampler->wheelSeek( 10 );
}



void TopWindow::seek( int v )
{
	double value = v * sampler->currentSceneDuration() / seekSlider->maximum();
	sampler->slideSeek( value );
}



QUndoStack* TopWindow::undoStackOf( Scene *scene )
{
	QUndoStack *stack = undoStacks.value( scene );
	if ( !stack ) {
		stack = new QUndoStack( &undoGroup );
		stack->setUndoLimit( 100 );
		undoStacks.insert( scene, stack );
	}
	return stack;
}



// the stacks of the timelines which are gone are deleted
static void pruneUndo( QHash<Scene*, QUndoStack*> &stacks, const QList<Scene*> &scenes )
{
	QHash<Scene*, QUndoStack*>::iterator it = stacks.begin();
	while ( it != stacks.end() ) {
		if ( scenes.contains( it.key() ) )
			++it;
		else {
			delete it.value();
			it = stacks.erase( it );
		}
	}
}



void TopWindow::clearUndo()
{
	pruneUndo( undoStacks, sampler->getSceneList() );
	foreach ( QUndoStack *stack, undoStacks )
		stack->clear();
}



QString TopWindow::timelineName( int index )
{
	QString name = sampler->getSceneList().at( index )->name();
	return name.isEmpty() ? tr("Timeline %1").arg( index + 1 ) : name;
}



void TopWindow::updateTimelineTabs()
{
	int n = sampler->getSceneList().count();
	bool b = timelineTabs->blockSignals( true );
	while ( timelineTabs->count() > n )
		timelineTabs->removeTab( timelineTabs->count() - 1 );
	while ( timelineTabs->count() < n )
		timelineTabs->addTab( "" );
	for ( int i = 0; i < n; ++i )
		timelineTabs->setTabText( i, timelineName( i ) );
	timelineTabs->setCurrentIndex( sampler->timelineIndex() );
	timelineTabs->blockSignals( b );
	timelineTabs->setVisible( n > 1 );
	deleteTimelineAction->setEnabled( n > 1 );
}



// the timeline of the sampler, in the view
void TopWindow::showTimeline()
{
	pruneUndo( undoStacks, sampler->getSceneList() );
	Scene *scene = sampler->getCurrentScene();
	QUndoStack *stack = undoStackOf( scene );
	undoGroup.setActiveStack( stack );
	timeline->setUndoStack( stack );
	timeline->setScene( scene );
	updateTimelineTabs();
}



void TopWindow::switchTimeline( int index )
{
	if ( index == sampler->timelineIndex() || index < 0 || index >= sampler->getSceneList().count() )
		return;
	leaveDemo( false );
	// its keys are those of the timeline being left
	if ( timelineStackedWidget->currentIndex() == 1 )
		animEditor->closeEditor();
	if ( !sampler->selectTimeline( index, timeline->playheadFrame() ) )
		return;
	showTimeline();
	double pts = sampler->timelinePTS();
	// Shown at its position, with no sound: the sampler has done it if it was showing the timelines,
	// and the player is to come back to them if it was showing a source.
	if ( !switchButton->isChecked() ) {
		sampler->setTimelinePTS( pts + sampler->getCurrentScene()->getProfile().getVideoFrameDuration() );
		switchButton->toggle();
	}
	emit setCursorPos( pts, false );
	updateInOutPoints();
}



void TopWindow::newTimeline()
{
	if ( openSourcesCounter != 0 )
		return;
	sampler->addTimeline();
	switchTimeline( sampler->getSceneList().count() - 1 );
}



void TopWindow::duplicateTimeline( int index )
{
	if ( openSourcesCounter != 0 )
		return;
	if ( index < 0 )
		index = sampler->timelineIndex();
	Scene *copy = sampler->addTimeline( index );
	copy->setName( tr("%1 (copy)").arg( timelineName( index ) ) );
	switchTimeline( sampler->getSceneList().count() - 1 );
}



void TopWindow::insertTimeline( int index )
{
	if ( index < 0 || index >= sampler->getSceneList().count() )
		return;
	Scene *other = sampler->getSceneList().at( index );
	// what the clip shows is named as the tab
	if ( other->name().isEmpty() )
		other->setName( timelineName( index ) );
	if ( timeline->insertTimeline( other ) )
		updateTimelineTabs();
}



void TopWindow::openClipTimeline()
{
	ClipViewItem *cv = timeline->selectedClip();
	if ( !cv )
		return;
	int index = sampler->getSceneList().indexOf( cv->getClip()->getSource()->getTimeline() );
	if ( index >= 0 )
		switchTimeline( index );
}



void TopWindow::renameTimeline( int index )
{
	if ( index < 0 )
		index = sampler->timelineIndex();
	bool ok;
	QString name = QInputDialog::getText( this, tr("Rename the timeline"), tr("Name:"), QLineEdit::Normal, timelineName( index ), &ok ).trimmed();
	if ( !ok )
		return;
	sampler->getSceneList().at( index )->setName( name );
	sampler->getSceneList().at( index )->refreshSource();
	updateTimelineTabs();
	timeline->update();
}



void TopWindow::deleteTimeline( int index )
{
	if ( index < 0 )
		index = sampler->timelineIndex();
	if ( sampler->getSceneList().count() < 2 )
		return;
	Scene *scene = sampler->getSceneList().at( index );
	// clips of the others show it
	QList<Scene*> users = sampler->timelinesShowing( scene );
	if ( !users.isEmpty() ) {
		showStatus( tr("This timeline is used in \"%1\".").arg( timelineName( sampler->getSceneList().indexOf( users.first() ) ) ) );
		updateTimelineTabs();
		return;
	}
	bool empty = true;
	foreach ( Track *t, scene->tracks )
		empty = empty && t->clipCount() == 0;
	if ( !empty && ask( this, tr("Delete the timeline"),
			tr("Delete the timeline \"%1\" and what it holds?\nThe files are kept.\nThis can not be undone.").arg( timelineName( index ) ),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No ) != QMessageBox::Yes ) {
		updateTimelineTabs();
		return;
	}
	if ( index == sampler->timelineIndex() ) {
		leaveDemo( false );
		if ( timelineStackedWidget->currentIndex() == 1 )
			animEditor->closeEditor();
	}
	bool shown = index == sampler->timelineIndex();
	// The history of the timelines which had it as a clip holds clips of its source, which goes with it: what they could
	// undo or redo would be freed memory. It can not be undone, as the question said.
	foreach ( Scene *user, scene->shownIn ) {
		if ( user != scene && sampler->getSceneList().contains( user ) && undoStacks.contains( user ) )
			undoStacks.value( user )->clear();
	}
	sampler->removeTimeline( index );
	if ( shown ) {
		showTimeline();
		double pts = sampler->timelinePTS();
		timelineSeek( pts );
		emit setCursorPos( pts, false );
		updateInOutPoints();
	}
	else {
		pruneUndo( undoStacks, sampler->getSceneList() );
		updateTimelineTabs();
	}
}



void TopWindow::timelineTabMenu( const QPoint &pos )
{
	int i = timelineTabs->tabAt( pos );
	if ( i < 0 )
		return;
	QMenu menu;
	menu.addAction( newTimelineAction );
	if ( i != sampler->timelineIndex() )
		menu.addAction( tr("Insert in the timeline shown"), this, [this, i](){ insertTimeline( i ); } );
	menu.addAction( tr("Duplicate"), this, [this, i](){ duplicateTimeline( i ); } );
	menu.addAction( tr("Rename..."), this, [this, i](){ renameTimeline( i ); } );
	menu.addAction( tr("Delete"), this, [this, i](){ deleteTimeline( i ); } )->setEnabled( sampler->getSceneList().count() > 1 );
	menu.exec( timelineTabs->mapToGlobal( pos ) );
}



void TopWindow:: timelineSeek( double pts )
{
	if ( !switchButton->isChecked() )
		switchButton->toggle();

	sampler->slideSeek( pts );
}



void TopWindow::animEditorSeek( double pts )
{
	// same frame alignment as when the playhead is dragged on the timeline
	double d = sampler->getCurrentScene()->getProfile().getVideoFrameDuration();
	timelineSeek( floor( pts / d + 1e-6 ) * d ); // the epsilon: an exact frame must not fall on the one before
}



void TopWindow::animGraphRestored( QList<Parameter*> params )
{
	bool shown = false;
	for ( int i = 0; i < params.count(); ++i )
		shown = animEditor->refreshParam( params[i] ) || shown;
	if ( !shown )
		timeline->refreshSelection();
}



void TopWindow::setComposerContext( GLWorkContext *context )
{
	if (!sampler->setComposerContext( context )) {
		QMessageBox::warning(this, tr("OpenGL error"), tr("Sorry, we require OpenGL 3.0 or higher."));
		exit(1);
	}
}



void TopWindow::setThumbContext( GLWorkContext *context )
{
	thumbnailer->setSharedContext( context );
}



void TopWindow::clipThumbRequest( ThumbRequest request )
{
	thumbnailer->pushRequest( request );
}



void TopWindow::openSources()
{
	QFileDialog dialog( this, tr("Open files"), openSourcesCurrentDir,
		"Videos(*.3gp *.ac3 *.avi *.dv *.eac3 *.flac *.flv *.jpg *.jpeg *.m2t *.mjpg *.mkv *.mov *.mp2 *.mp3 *.mp4 *.mpa *.mpc *.mpeg *.mpg *.mts *.ogg *.png *.ts *.vob *.wav *webm *.wma *.wmv)" );
	dialog.setFileMode( QFileDialog::ExistingFiles );
	configureFileDialog( dialog );
	QStringList list;
	if ( dialog.exec() )
		list = dialog.selectedFiles();

	if ( !list.isEmpty() ) {
		openSourcesCurrentDir = QFileInfo( list[0] ).absolutePath();

		for ( int i = 0; i < list.count(); ++i ) {
			if ( sourcePage->exists( list[i] ) )
				duplicateOpenSources.append( QFileInfo( list[i] ).fileName() );
			else {
				if ( thumbnailer->pushRequest( ThumbRequest( list[i] ) ) )
					++openSourcesCounter;
			}
		}
		if ( !openSourcesCounter )
			unsupportedDuplicateMessage();
	}
}



void TopWindow::unsupportedDuplicateMessage()
{
	QMessageBox msgBox;
	msgBox.setText( tr("Some files are unsupported or already part of the project.") );
	msgBox.setDetailedText( unsupportedOpenSources.join( "\n" ) + "\n" + duplicateOpenSources.join( "\n" ) );
	msgBox.exec();

	unsupportedOpenSources.clear();
	duplicateOpenSources.clear();
}



void TopWindow::requestBuiltinThumb(QString name, int type)
{
	thumbnailer->pushRequest(ThumbRequest(name, true, type));
}



void TopWindow::thumbResultReady( ThumbRequest result )
{
	if ( result.typeOfRequest == ThumbRequest::THUMB ) {
		timeline->thumbResultReady( result );
		return;
	}

	if ( result.typeOfRequest == ThumbRequest::SHADER ) {
		ShaderEdit *edit = (ShaderEdit*)result.caller;
		if ( edit )
			edit->setCompileResult( result.filePath );
		return;
	}
	
	if ( result.typeOfRequest == ThumbRequest::BUILTIN ) {
		sourcePage->addBuiltin( result.filePath, QPixmap::fromImage( result.thumb ) );
		return;
	}

	if ( projectLoader ) {
		Source *source = NULL;
		for ( int i = 0; i < projectLoader->sourcesList.count(); ++i ) {
			if ( projectLoader->sourcesList[i]->getFileName() == result.filePath ) {
				source = projectLoader->sourcesList.takeAt( i );
				break;
			}
		}

		if ( !source ) // what happens???
			return;

		if ( !result.thumb.isNull() ) {
			if ( !source->getType() )
				source->setAfter( (InputBase::InputType)result.inputType, result.profile );
			sourcePage->addSource( QPixmap::fromImage( result.thumb ), source );
		}
		else {
			for ( int k = 0; k < projectLoader->sceneList.count(); ++k ) {
				Scene *scene = projectLoader->sceneList[k];
				for ( int i = 0; i < scene->tracks.count(); ++i ) {
					Track *t = scene->tracks.at(i);
					for ( int j = 0; j < t->clipCount(); ++j ) {
						Clip *c = t->clipAt( j );
						if ( c->sourcePath() == source->getFileName() ) {
							t->removeClip( j-- );
							delete c;
						}
					}
				}
			}
			unsupportedOpenSources.append( source->getFileName() );
			delete source;
		}

		if ( !projectLoader->sourcesList.count() )
			finishProjectLoading();
	}
	else {
		if ( !result.thumb.isNull() ) {
			Source *source = new Source( (InputBase::InputType)result.inputType, result.filePath, result.profile );
			sourcePage->addSource( QPixmap::fromImage( result.thumb ), source );
		}
		else
			unsupportedOpenSources.append( QFileInfo( result.filePath ).fileName() );

		if ( --openSourcesCounter == 0 ) {
			if ( unsupportedOpenSources.count() || duplicateOpenSources.count() )
				unsupportedDuplicateMessage();
		}
	}
}



// once all the sources of the project have been probed
void TopWindow::finishProjectLoading()
{
	setEnabled( true );
	sampler->setSceneList( projectLoader->sceneList );
	sampler->requestAudioAnalyses();
	showTimeline();
	timelineSeek( 0 );
	emit startOSDTimer( false );

	if ( projectLoader->readError ) {
		QMessageBox msgBox;
		msgBox.setText( tr("Some errors occured while reading the project file.\nCheck the timeline.") );
		msgBox.exec();
	}
	else if ( unsupportedOpenSources.count() ) {
		QMessageBox msgBox;
		msgBox.setText( tr("Some sources are unsupported or missing.\nCorresponding clips have been removed.\nThe project is marked as changed: saving it forgets them, so keep the file as it is if they are to come back.") );
		msgBox.setDetailedText( unsupportedOpenSources.join( "\n" ) );
		msgBox.exec();
	}
	// clips were left out: the project is not as the file is, and saving it would forget them for good
	bool leftOut = projectLoader->readError || unsupportedOpenSources.count();
	delete projectLoader;
	projectLoader = NULL;
	if ( !loadingBackup )
		savedState = leftOut ? QByteArray( "left out" ) : projectState();
}



bool TopWindow::saveProject()
{
	if ( currentProjectFile.isEmpty() )
		return saveProjectAs();

	return writeProject( currentProjectFile );
}



bool TopWindow::saveProjectAs()
{
	QFileDialog dialog( this, tr("Save project"), openProjectCurrentDir, "MachinTruc(*.mct)" );
	dialog.setAcceptMode( QFileDialog::AcceptSave );
	dialog.setDefaultSuffix( "mct" );
	configureFileDialog( dialog );
	if ( !currentProjectFile.isEmpty() )
		dialog.selectFile( currentProjectFile );
	if ( dialog.exec() != QDialog::Accepted )
		return false;
	QString file = dialog.selectedFiles().value( 0 );
	if ( file.isEmpty() || !writeProject( file ) )
		return false;

	// the project is now this file
	openProjectCurrentDir = QFileInfo( file ).absolutePath();
	currentProjectFile = file;
	return true;
}



bool TopWindow::writeProject( const QString &filename )
{
	ProjectFile xml;
	if ( !xml.saveProject( sourcePage->getAllSources(false), sampler, filename ) ) {
		QMessageBox::warning( this, tr("Error"), tr("The project could not be saved to %1").arg( filename ) );
		return false;
	}

	vw->showOSDMessage( QString( tr("Saved: %1") ).arg(filename), 3 );
	savedState = projectState();
	addRecentProject( filename );
	removeBackup();
	return true;
}






bool TopWindow::canReplaceProject()
{
	if ( openSourcesCounter != 0 ) {
		QMessageBox msgBox;
		msgBox.setText( tr("You can't load a project while files are being loaded.\nWait until the operation has completed.") );
		msgBox.exec();
		return false;
	}

	return saveAndContinue();
}



void TopWindow::about()
{
	QString text = QString( "<h3>MachinTruc %1</h3>" ).arg( machintrucVersion().toHtmlEscaped() )
		+ "<p>" + tr( "Free software, under the GNU GPL v2." ) + "<br>"
		+ "<a href=\"https://machintruc.hftom.fr/\">machintruc.hftom.fr</a></p>"
		+ QString( "<p><small>Qt %1, FFmpeg %2, Movit (API %3)</small></p>" ).arg( qVersion() ).arg( av_version_info() ).arg( MOVIT_VERSION );
	QMessageBox::about( this, tr( "About MachinTruc" ), text );
}



void TopWindow::openProject()
{
	if ( !canReplaceProject() )
		return;

	QFileDialog dialog( this, tr("Open project"), openProjectCurrentDir, "MachinTruc(*.mct)" );
	dialog.setFileMode( QFileDialog::ExistingFile );
	configureFileDialog( dialog );
	QString file;
	if ( dialog.exec() )
		file = dialog.selectedFiles().value( 0 );

	if ( file.isEmpty() )
		return;

	openProjectFile( file );
}



void TopWindow::openProjectFile( const QString &file )
{
	leaveDemo( false );
	showProjectClipsPage();
	sampler->clearAll();
	showTimeline();
	sourcePage->clearAllSources();
	updateInOutPoints();
	clearUndo();
	QTimer::singleShot( VIDEOCLEARDELAY, vw, SLOT(clear()) );

	QString backup; // unused here

	loadingBackup = false;
	if (loadProject( file, backup )) {
		QFileInfo fi( file );
		openProjectCurrentDir = fi.absolutePath();
		currentProjectFile = fi.absoluteFilePath();
		addRecentProject( currentProjectFile );
	}
	else {
		QMessageBox msgBox;
		msgBox.setText( tr("Project loading failed.\nThe file seems corrupted.") );
		msgBox.exec();
	}
}



void TopWindow::addRecentProject( const QString &file )
{
	QString path = QFileInfo( file ).absoluteFilePath();
	QStringList list = appConfig.value( RECENTPROJECTS ).toStringList();
	list.removeAll( path );
	list.prepend( path );
	while ( list.count() > MAXRECENTPROJECTS )
		list.removeLast();
	appConfig.setValue( RECENTPROJECTS, list );
}



void TopWindow::fillRecentMenu()
{
	recentMenu->clear();
	int n = 0;
	foreach ( const QString &path, appConfig.value( RECENTPROJECTS ).toStringList() ) {
		QFileInfo info( path );
		// not shown while it is not there, a removable disk may come back
		if ( !info.exists() )
			continue;
		++n;
		QString folder = info.absolutePath();
		if ( folder.startsWith( QDir::homePath() + "/" ) )
			folder.replace( 0, QDir::homePath().length(), "~" );
		QString text = QString( "%1  (%2)" ).arg( info.completeBaseName() ).arg( folder ).replace( "&", "&&" );
		// 1 to 9 then 0 as keys
		QString number = n < 10 ? QString( "&%1" ).arg( n ) : QString( "1&0" );
		QAction *action = recentMenu->addAction( number + "  " + text );
		connect( action, &QAction::triggered, [this, path](){
			if ( canReplaceProject() )
				openProjectFile( path );
		} );
	}
	if ( n ) {
		recentMenu->addSeparator();
		connect( recentMenu->addAction( tr("Clear the list") ), &QAction::triggered, [this](){
			appConfig.remove( RECENTPROJECTS );
		} );
	}
	recentMenu->setEnabled( n > 0 );
}



bool TopWindow::loadProject(QString filename, QString &backupFilename)
{
	leaveDemo( false );
	bool ret = false;

	showProjectClipsPage();
	sampler->clearAll();
	showTimeline();
	sourcePage->clearAllSources();
	updateInOutPoints();
	clearUndo();
	QTimer::singleShot( VIDEOCLEARDELAY, vw, SLOT(clear()) );
	// the previous project is gone, whether the new one loads or not
	currentProjectFile = "";
	savedState.clear();

	projectLoader = new ProjectFile();

	if ( projectLoader->loadProject( filename, sourcePage->getBuiltinSources() ) ) {
		int i;
		for ( i = 0; i < projectLoader->sourcesList.count(); ++i ) {
			thumbnailer->pushRequest( ThumbRequest( projectLoader->sourcesList[i]->getFileName(), projectLoader->sourcesList[i]->getType() ) );
		}
		if ( i > 0 ) {
			setEnabled( false );
			emit startOSDTimer( true );
		}
		backupFilename = projectLoader->backupFilename;
		ret = true;
		// a project of titles only has no file to wait for
		if ( i == 0 )
			finishProjectLoading();
	}
	else {
		while ( projectLoader->sourcesList.count() )
			delete projectLoader->sourcesList.takeFirst();

		while ( projectLoader->sceneList.count() )
			delete projectLoader->sceneList.takeFirst();

		delete projectLoader;
		projectLoader = NULL;
	}

	return ret;
}
