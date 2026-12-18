#ifndef TOPWINDOW_H
#define TOPWINDOW_H

#include <QMainWindow>
#include <QSlider>
#include <QProgressDialog>
#include <QTimer>
#include <QTabBar>
#include <QUndoGroup>
#include <QHash>

#include "ui_mainwindow.h"

#include "gui/filter/shaderedit.h"
#include "gui/projectclipspage.h"
#include "gui/fxpage.h"
#include "gui/fxsettingspage.h"
#include "gui/appconfig.h"
#include "gui/hintbar.h"

#include "engine/thumbnailer.h"
#include "engine/composer.h"
#include "videoout/videowidget.h"
#include "timeline/timeline.h"
#include "animation/animeditor.h"
#include "projectfile.h"
#include "clipboard.h"



class MemoryFrame : public QFrame
{
	Q_OBJECT
public:
	MemoryFrame( QWidget *parent, MemChunk *c ) : QFrame( parent ), chunk(c) {
		setFixedSize( 128, 10 );
		setFrameStyle( QFrame::NoFrame );
	}
	virtual void paintEvent ( QPaintEvent* ) {
		int h = height();
		QPainter p;
		p.begin( this );
		for ( int i = 0; i < 128; ++i ) {
			if ( chunk->used[i] ) {
				if ( chunk->sliceSize == 1048576 )
					p.setPen( QColor("orange") );
				else if ( chunk->sliceSize == 102400 )
					p.setPen( QColor("cyan") );
				else
					p.setPen( QColor("white") );
			}
			else
				p.setPen( QColor("black") );
			p.drawLine( i, 0, i, h );
		}	
	}
	
	MemChunk *chunk;
};



class MemDialog : public QDialog
{
	Q_OBJECT
public:
	MemDialog( QWidget *parent ) : QDialog( parent ) {
		box = new QBoxLayout( QBoxLayout::TopToBottom );
		check();
		setLayout( box );
		
		connect( &timer, SIGNAL(timeout()), this, SLOT(refresh()) );
		timer.start( 300 );
	}
	
private slots:
	void refresh() {
		check();
		for ( int i = 0; i < memFrames.count(); ++i )
			memFrames[i]->update();
	}
	
private:
	void check() {
		while( !memFrames.isEmpty() )
			delete memFrames.takeFirst();

		BufferPool *p = BufferPool::globalInstance();
		for ( int i = 0; i < 3; ++i ) {
			for ( int j = 0; j < p->chunkList[i]->count(); ++j ) {
				MemoryFrame *m = new MemoryFrame( this, p->chunkList[i]->at( j ) );
				box->addWidget( m );
				memFrames.append( m );
			}
		}
	}
	
	QBoxLayout* box;
	QTimer timer;
	QList<MemoryFrame*> memFrames;
};



class SeekSlider : public QSlider
{
	Q_OBJECT
public:
	explicit SeekSlider(QWidget *parent) : QSlider(parent), buttonDown( false ), markStart( -1 ), markEnd( -1 ) { }
	~SeekSlider() { }
	bool isButtonDown() { return buttonDown; }
	// part of the source between its in and out points, from 0 to 1; hidden if start < 0
	void setMarkedRange( double start, double end ) {
		markStart = start;
		markEnd = end;
		update();
	}

private:
	void mousePressEvent(QMouseEvent *event) {
		buttonDown = true;
		int buttons = style()->styleHint(QStyle::SH_Slider_AbsoluteSetButtons);
		Qt::MouseButton button = static_cast<Qt::MouseButton>(buttons & (~(buttons - 1)));
		QMouseEvent modifiedEvent(event->type(), event->pos(), event->globalPos(), button,
			event->buttons() ^ event->button() ^ button, event->modifiers());
		QSlider::mousePressEvent(&modifiedEvent);
	}
	
	void mouseReleaseEvent(QMouseEvent *event) {
		buttonDown = false;
		QSlider::mouseReleaseEvent( event );
	}
	
	void paintEvent(QPaintEvent *event) {
		QSlider::paintEvent( event );
		if ( markStart < 0 )
			return;
		// the center of the handle moves between these positions
		QStyleOptionSlider option;
		initStyleOption( &option );
		int handle = style()->subControlRect( QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this ).width();
		int left = handle / 2 + markStart * (width() - handle);
		int right = handle / 2 + markEnd * (width() - handle);
		QPainter painter( this );
		QColor color( 255, 170, 0 );
		painter.fillRect( left, height() - 4, qMax( right - left, 1 ), 3, color );
		painter.fillRect( left, height() - 9, 2, 8, color );
		painter.fillRect( right - 2, height() - 9, 2, 8, color );
	}

	bool buttonDown;
	double markStart, markEnd;
};



class Thumbnailer;



class ScopePanel;
class TimelineOverview;
class DemoLoop;
class VuMeter;



class TopWindow : public QMainWindow, protected Ui::MainWindow
{
	Q_OBJECT
public:
	// the playhead of the timeline, whatever the player shows
	void movePlayhead( double pts );
	// a short message over the video
	void showMessage( const QString &text );
	// a message in the status bar for a few seconds, in the color of the alerts: for what is refused
	void showStatus( const QString &text );
	// a message which is not an alert
	void showInfo( const QString &text );
	TopWindow();
	
	// "preset" is the row of the preset when what is dragged is one, -1 otherwise
	Source* getDroppedCut( int index, QString mime, QString filename, double &start, double &len, int *preset = NULL );
	// the effects of a preset of the list, for a clip
	QList< QSharedPointer<GLFilter> > presetFilters( int row, double position, double length, bool keepTiming = false );
	Preset presetAt( int row ) const { return sourcePage->presetAt( row ); }
	Sampler* getSampler() { return sampler; };
	void timelineTrackAddRemove( int index, bool remove );
	QList<Source*> getAllSources();
	QList<Source*> getBuiltinSources();
	QList<Source*> getSelectedSources();

public slots:
	void showWaveforms( bool b );
	void showFilmstrip( bool b );
	void clipThumbRequest( ThumbRequest request );
	
protected:
	void closeEvent( QCloseEvent *event );
	void keyPressEvent( QKeyEvent *event );
	// follows the clicks, to know whom the Delete key is for
	bool eventFilter( QObject *object, QEvent *event );
	void keyReleaseEvent( QKeyEvent *event );

private slots:
	void showMemoryInfo();
	
	bool saveAndContinue();
	void doBackup();
	void loadBackup();
	
	void renderDialog();
	void renderStart( double startPts, QSize out );
	void renderFinished( double pts );
	
	void openSources();
	void thumbResultReady( ThumbRequest result );
	void requestBuiltinThumb(QString name, int type);
	
	void trackRequest( bool rm, int index );
	void clipAddedToTimeline( Profile );
	void projectSettings( int warn = 0 );
	void menuProjectSettings();

	void newProject();
	// both return false if the project has not been saved
	bool saveProject();
	bool saveProjectAs();
	void openProject();
	void about();
	void fillRecentMenu();
	
	void ensureVisible( const QGraphicsItem *it );
	void centerOn( const QGraphicsItem *it );
	void showProjectClipsPage();
	void showFxPage();
	void showFxSettingsPage();

	void setComposerContext( GLWorkContext* );
	void setThumbContext( GLWorkContext* );
	void sourceActivated();
	void showActiveSource();
	void currentFramePts( double d );
	void modeSwitched();
	// the player shows what this effect does on a picture of its own
	void showDemo( QString identifier, QString name );
	void showTransitionDemo( QString identifier, QString name, bool video );
	// the player shows a pattern as it would be in the timeline
	void showPattern( Source *source );
	void showPreset( int row );
	// the effects of a clip are kept as a compound effect of the user
	void saveAsPreset( Clip *clip );

	void setInPoint();
	void setOutPoint();
	void markZoneStart() { timeline->markZoneStart(); }
	void markZoneEnd() { timeline->markZoneEnd(); }
	void updateInOutPoints();
	void updateMonitorMode();
	void switchMonitor();
	void showTimelineInPlayer();
	void projectSettingsAfterDrop();
	// the previewed source, put at the playhead
	void placeSource( bool overwrite, bool allTracks );
	void dragFromPreview();
	void sourcePropertiesChanged( Source *source );
	void videoOverlayHovered( int flags );

	void composerPaused( bool b );
	void playPause( bool playing );
	void videoPlayPause();
	void muteSound();
	void mutePicture();
	void playForward();
	void playBackward();
	void playFaster();
	void playSlower();
	void seekPrevious();
	void seekNext();
	void seekBackward();
	void seekForward();
	void seek( int v );
	void timelineSeek( double pts );
	void switchTimeline( int index );
	void newTimeline();
	void duplicateTimeline( int index = -1 );
	void renameTimeline( int index = -1 );
	void deleteTimeline( int index = -1 );
	void timelineTabMenu( const QPoint &pos );
	// a clip of the timeline, in the one shown
	void insertTimeline( int index );
	void openClipTimeline();
	void animEditorSeek( double pts );
	void animGraphRestored( QList<Parameter*> params );
	
	void editAnimation( FilterWidget *f, ParameterWidget *pw, Parameter *p );
	void quitEditor();
	void hideAnimEditor(int);
	
	void selectAll();
	void moveMulti();

	void editCopy();
	void editCut();
	void editPaste();

	void zoomIn();
	void zoomOut();
	
	void filterCopy(QList< QSharedPointer<Filter> >, bool audio);
	
private:
	bool ignoreBackgroundJobsRunning();
	bool loadProject(QString filename, QString &backupFilename);
	bool writeProject( const QString &filename );
	// what must be done before another project replaces this one, false to keep it
	bool canReplaceProject();
	void openProjectFile( const QString &file );
	// the project goes first in the list of the recent ones
	void addRecentProject( const QString &file );
	QMenu *recentMenu;
	QAction *actionQuit, *reopenAction;
	void finishProjectLoading();
	// the project as it would be saved now
	QByteArray projectState();
	bool isProjectModified();
	void removeBackup();
	void unsupportedDuplicateMessage();
	
	ProjectSourcesPage *sourcePage;
	FxPage *fxPage;
	FxSettingsPage *fxSettingsPage;
	
	TimelineGraphicsView *timelineView;
	TimelineOverview *timelineOverview;
	Timeline *timeline;
	AnimEditor *animEditor;
	
	VideoWidget *vw;
	ScopePanel *scopePanel;
	QAction *scopeAction;
	QAction *scrubAction;
	VuMeter *vuMeter;
	QAction *meterColorActions[3];
	QAction *waveformAction;
	QAction *filmstripAction;
	Sampler *sampler;

	QAction *clearZoneAction;
	// back to what the player showed before the demonstration, with restore
	void leaveDemo( bool restore = true );

	Source *demoSource;
	Source *demoSourceB;
	// the sounds of the demonstrations, never released, NULL if unreadable
	// the picture the effects are shown on, NULL if it can not be read
	Source* demoPicture();
	Source* demoSound( const QString &name );
	QHash< QString, Source* > demoSounds;
	double demoLength;
	// of an effect in the player, looping unless paused
	bool demo, timelineBeforeDemo;
	// what the player showed at the last update: the frame and the badge change with it
	QString monitorKey;
	DemoLoop *demoLoop;
	QString demoName;
	// what is written over the picture at each start of the demonstration
	QString demoMessage;
	// the player shows this source with these effects, looping, in place of the media
	void startDemo( Source *source, const QList< QSharedPointer<GLFilter> > &filters,
		const QList<PreviewSound> &sounds, double length, bool still, double start = 0 );
	SeekSlider *seekSlider;	
	
	QString openSourcesCurrentDir, openProjectCurrentDir, currentProjectFile;
	QStringList unsupportedOpenSources;
	QStringList duplicateOpenSources;
	int openSourcesCounter;
	
	ProjectFile *projectLoader;
	// the project as last saved or opened
	QByteArray savedState;
	// the project being loaded is an auto recovery, which is not saved
	bool loadingBackup;
	Thumbnailer *thumbnailer;
	
	Profile tempProfile;
	AppConfig appConfig;
	// the options of the window as they are now, and as they were last saved
	QVariantMap currentSettings() const;
	void saveSettings();
	QVariantMap savedSettings;
	QTimer backupTimer;
	HintBar *hintBar;
	
	ClipBoard *clipboard;
	
	// Each timeline has its own undo stack: an edit is not to be undone on another one.
	QUndoGroup undoGroup;
	QHash<Scene*, QUndoStack*> undoStacks;
	QUndoStack* undoStackOf( Scene *scene );
	void clearUndo();
	// shows the timeline of the sampler in the view, with its tabs
	void showTimeline();
	void updateTimelineTabs();
	QString timelineName( int index );
	QTabBar *timelineTabs;
	QAction *newTimelineAction, *duplicateTimelineAction, *renameTimelineAction, *deleteTimelineAction;
	QAction *openClipTimelineAction;
	QMenu *insertTimelineMenu;
	
signals:
	void startOSDTimer( bool );
	void timelineReadyForEncode();
	void setCursorPos( double pts, bool isPlaying );
};
#endif // TOPWINDOW_H
