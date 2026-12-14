#include <QLabel>
#include <QVBoxLayout>

#include "engine/filtercollection.h"
#include "gui/fxpage.h"
#include "gui/selectionbanner.h"
#include "timeline/timeline.h"
#include "effectlistview.h"



FxPage::FxPage()
	: currentEffectsWidget( NULL ),
	effectsWidgetLayout( NULL ),
	currentEffectsWidgetAudio( NULL ),
	effectsWidgetLayoutAudio( NULL )
{
	setupUi( this );
	
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	
	connect( tabWidget, SIGNAL(currentChanged( int)), this, SLOT(tabChanged(int)) );
	
	videoEffectsListView->setModel( new EffectListModel( &fc->videoFilters ) );
	videoGraph = new Graph();
	videoGraphView->setScene( videoGraph );
	connect( videoGraph, SIGNAL(showVerticalScrollBar(bool)), videoGraphView, SLOT(showVerticalScrollBar(bool)) );
	connect( videoGraphView, SIGNAL(sizeChanged(const QSize&)), videoGraph, SLOT(viewSizeChanged(const QSize&)) );
	connect( videoGraph, SIGNAL(filterSelected(Clip*,int)), this, SLOT(videoFilterSelected(Clip*,int)) );
	connect( videoGraph, SIGNAL(filtersDeleted(Clip*,QList< QSharedPointer<Filter> >)), this, SIGNAL(filtersDeleted(Clip*,QList< QSharedPointer<Filter> >)) );
	connect( videoGraph, SIGNAL(filterAdded(ClipViewItem*,QString,int)), this, SIGNAL(filterAdded(ClipViewItem*,QString,int)) );
	connect( videoGraph, SIGNAL(filterReordered(Clip*,bool,int,int)), this, SIGNAL(filterReordered(Clip*,bool,int,int)) );
	connect( videoGraph, SIGNAL(filtersBypassed(Clip*,QList< QSharedPointer<Filter> >,bool)), this, SIGNAL(filtersBypassed(Clip*,QList< QSharedPointer<Filter> >,bool)) );
	connect( videoGraph, SIGNAL(showEffect(int)), this, SLOT(showVideoEffect(int)) );
	connect( videoGraph, SIGNAL(filterCopy(QList< QSharedPointer<Filter> >,bool)), this, SIGNAL(filterCopy(QList< QSharedPointer<Filter> >,bool)) );
	
	audioEffectsListView->setModel( new EffectListModel( &fc->audioFilters ) );
	audioGraph = new Graph( true );
	audioGraphView->setScene( audioGraph );
	connect( audioGraph, SIGNAL(showVerticalScrollBar(bool)), audioGraphView, SLOT(showVerticalScrollBar(bool)) );
	connect( audioGraphView, SIGNAL(sizeChanged(const QSize&)), audioGraph, SLOT(viewSizeChanged(const QSize&)) );
	connect( audioGraph, SIGNAL(filterSelected(Clip*,int)), this, SLOT(audioFilterSelected(Clip*,int)) );
	connect( audioGraph, SIGNAL(filtersDeleted(Clip*,QList< QSharedPointer<Filter> >)), this, SIGNAL(filtersDeleted(Clip*,QList< QSharedPointer<Filter> >)) );
	connect( audioGraph, SIGNAL(filterAdded(ClipViewItem*,QString,int)), this, SIGNAL(filterAdded(ClipViewItem*,QString,int)) );
	connect( audioGraph, SIGNAL(filterReordered(Clip*,bool,int,int)), this, SIGNAL(filterReordered(Clip*,bool,int,int)) );
	connect( audioGraph, SIGNAL(filtersBypassed(Clip*,QList< QSharedPointer<Filter> >,bool)), this, SIGNAL(filtersBypassed(Clip*,QList< QSharedPointer<Filter> >,bool)) );
	connect( audioGraph, SIGNAL(showEffect(int)), this, SLOT(showAudioEffect(int)) );
	connect( audioGraph, SIGNAL(filterCopy(QList< QSharedPointer<Filter> >,bool)), this, SIGNAL(filterCopy(QList< QSharedPointer<Filter> >,bool)) );

	// a click shows what the effect does
	connect( videoEffectsListView, &QAbstractItemView::clicked, [this, fc]( const QModelIndex &index ) {
		emit demoRequested( fc->videoFilters.at( index.row() ).identifier, fc->videoFilters.at( index.row() ).name );
	} );
	connect( audioEffectsListView, &QAbstractItemView::clicked, [this, fc]( const QModelIndex &index ) {
		emit demoRequested( fc->audioFilters.at( index.row() ).identifier, fc->audioFilters.at( index.row() ).name );
	} );

	buildTransitionsTab();

	// a double click adds the effect at the end, as a drop does
	connect( videoEffectsListView, &QAbstractItemView::doubleClicked, [this, fc]( const QModelIndex &index ) {
		if ( videoGraph->getClip() )
			emit filterAdded( videoGraph->getClip(), fc->videoFilters.at( index.row() ).identifier, -1 );
	} );
	connect( audioEffectsListView, &QAbstractItemView::doubleClicked, [this, fc]( const QModelIndex &index ) {
		if ( audioGraph->getClip() )
			emit filterAdded( audioGraph->getClip(), fc->audioFilters.at( index.row() ).identifier, -1 );
	} );
}



void FxPage::buildTransitionsTab()
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	QWidget *tab = new QWidget();
	QVBoxLayout *box = new QVBoxLayout( tab );
	box->setContentsMargins( 4, 4, 4, 4 );
	struct Part { const char *title; QList<FilterEntry> *entries; bool video; const char *mime; };
	Part parts[] = { { QT_TR_NOOP("Picture"), &fc->videoTransitions, true, MIMETYPETRANSITIONVIDEO }, { QT_TR_NOOP("Sound"), &fc->audioTransitions, false, MIMETYPETRANSITIONAUDIO } };
	for ( const Part &part : parts ) {
		box->addWidget( new QLabel( "<b>" + tr( part.title ) + "</b>" ) );
		EffectListView *view = new EffectListView();
		view->setModel( new EffectListModel( part.entries, part.mime ) );
		view->setViewMode( QListView::IconMode );
		view->setResizeMode( QListView::Adjust );
		view->setWordWrap( true );
		view->setSpacing( 4 );
		view->setFocusPolicy( Qt::NoFocus );
		view->setDragEnabled( true );
		view->setEditTriggers( QAbstractItemView::NoEditTriggers );
		view->setToolTip( tr("Click to see it, drag it onto the transition of a cut of the timeline.") );
		QList<FilterEntry> *entries = part.entries;
		bool video = part.video;
		connect( view, &QAbstractItemView::clicked, [this, entries, video]( const QModelIndex &index ) {
			emit transitionDemoRequested( entries->at( index.row() ).identifier, entries->at( index.row() ).name, video );
		} );
		box->addWidget( view, 1 );
	}
	transitionsTab = tab;
	tabWidget->addTab( tab, QIcon( ":/toolbar/icons/video_icon.png" ), tr("Transitions") );
}



bool FxPage::isEffectsArea( QWidget *widget ) const
{
	foreach ( QWidget *area, QList<QWidget*>() << videoGraphView << videoEffectsWidget << audioGraphView << audioEffectsWidget ) {
		if ( widget == area || area->isAncestorOf( widget ) )
			return true;
	}
	return false;
}



void FxPage::setHasKeys( bool b )
{
	if ( b == hasKeys() )
		return;
	videoGraph->setHasKeys( b );
	audioGraph->setHasKeys( b );
}



bool FxPage::hasKeys() const
{
	return videoGraph->hasKeys();
}



void FxPage::deleteSelected()
{
	// of the tab shown
	if ( tabWidget->currentIndex() == 0 )
		videoGraph->deleteSelected();
	else if ( tabWidget->currentIndex() == 1 )
		audioGraph->deleteSelected();
}



void FxPage::clipSelected( ClipViewItem *clip )
{
	videoGraph->setCurrentClip( clip );
	audioGraph->setCurrentClip( clip );
}


// emit updateFrame() to show/hide OVD
// how many clips the settings of this effect of the clip go to: 1 if it is alone
int FxPage::sharedWith( Clip *, QSharedPointer<Filter> f )
{
	ClipViewItem *item = videoGraph->getClip();
	if ( !item || !item->scene() )
		return 1;
	return static_cast<Timeline*>( item->scene() )->filtersSharingSettings( f ).count();
}



void FxPage::videoFilterSelected( Clip *c, int index )
{
	emit currentFilterChanged( 0 );

	if ( currentEffectsWidget ) {
		delete currentEffectsWidget;
		currentEffectsWidget = NULL;
		effectsWidgetLayout = NULL;
	}
	
	if ( !c || index < 0 || index >= c->videoFilters.count() ) {
		emit updateFrame();
		return;
	}
	
	currentEffectsWidget = new QWidget();
	effectsWidgetLayout = new QGridLayout( currentEffectsWidget );
	FilterWidget *fw = new FilterWidget( currentEffectsWidget, c, c->videoFilters.at( index ) );
	connect( fw, SIGNAL(updateFrame()), this, SIGNAL(updateFrame()) );
	connect( fw, SIGNAL(editAnimation(FilterWidget*,ParameterWidget*,Parameter*)), this, SIGNAL(editAnimation(FilterWidget*,ParameterWidget*,Parameter*)) );
	connect( fw, SIGNAL(compileShaderRequest(ThumbRequest)), this, SIGNAL(compileShaderRequest(ThumbRequest)) );
	connect( fw, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)), this, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)) );
	connect( fw, SIGNAL(reloadCurrentFilter()), videoGraph, SLOT(reloadCurrentFilter()) );
	connect( this, SIGNAL(ovdValueChanged(ParameterWidget*)), fw, SLOT(ovdValueChanged(ParameterWidget*)) );
	int others = sharedWith( c, c->videoFilters.at( index ) );
	if ( others > 1 ) {
		QLabel *banner = newSelectionBanner();
		banner->setText( tr("The settings apply to this effect on the %n selected clip(s).", "", others) );
		banner->setHidden( false );
		effectsWidgetLayout->addWidget( banner, 0, 1 );
	}
	effectsWidgetLayout->addWidget( fw, others > 1 ? 1 : 0, 1 );
	effectsWidgetLayout->setRowStretch( 2, 1 );
	videoEffectsWidget->setWidget( currentEffectsWidget );
	
	emit updateFrame();
}



void FxPage::audioFilterSelected( Clip *c, int index )
{
	emit currentFilterChanged( 0 );

	if ( currentEffectsWidgetAudio ) {
		delete currentEffectsWidgetAudio;
		currentEffectsWidgetAudio = NULL;
		effectsWidgetLayoutAudio = NULL;
	}
	
	if ( !c || index < 0 || index >= c->audioFilters.count() )
		return;
	
	currentEffectsWidgetAudio = new QWidget();
	effectsWidgetLayoutAudio = new QGridLayout( currentEffectsWidgetAudio );
	FilterWidget *fw = new FilterWidget( currentEffectsWidgetAudio, c, c->audioFilters.at( index ) );
	connect( fw, SIGNAL(updateFrame()), this, SIGNAL(updateFrame()) );
	connect( fw, SIGNAL(editAnimation(FilterWidget*,ParameterWidget*,Parameter*)), this, SIGNAL(editAnimation(FilterWidget*,ParameterWidget*,Parameter*)) );
	connect( fw, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)), this, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)) );
	int others = sharedWith( c, c->audioFilters.at( index ) );
	if ( others > 1 ) {
		QLabel *banner = newSelectionBanner();
		banner->setText( tr("The settings apply to this effect on the %n selected clip(s).", "", others) );
		banner->setHidden( false );
		effectsWidgetLayoutAudio->addWidget( banner, 0, 1 );
	}
	effectsWidgetLayoutAudio->addWidget( fw, others > 1 ? 1 : 0, 1 );
	effectsWidgetLayoutAudio->setRowStretch( 2, 1 );
	audioEffectsWidget->setWidget( currentEffectsWidgetAudio );
}



void FxPage::tabChanged( int index )
{
	Q_UNUSED( index );
	audioGraph->hiddenEffect();
	videoGraph->hiddenEffect();
	emit showEffect( true, -1 );
	emit currentFilterChanged( 0 );
}



void FxPage::showVideoEffect( int index )
{
	audioGraph->hiddenEffect();
	emit showEffect( true, index );
}



void FxPage::showAudioEffect( int index )
{
	videoGraph->hiddenEffect();
	emit showEffect( false, index );
}
