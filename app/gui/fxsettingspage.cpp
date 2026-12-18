#include <QGridLayout>
#include <QVBoxLayout>

#include "engine/filtercollection.h"

#include "gui/filter/filterwidget.h"
#include "gui/effectlistview.h"
#include "gui/fxsettingspage.h"
#include "gui/selectionbanner.h"
#include "timeline/timeline.h"



FxSettingsPage::FxSettingsPage()
	: currentEffectWidget( NULL ),
	effectWidgetLayout( NULL ),
	currentEffectWidgetAudio( NULL ),
	effectWidgetLayoutAudio( NULL ),
	currentClip( NULL ),
	groupLabel( NULL ),
	noTransitionLabel( NULL ),
	tabs( NULL )
{
	setupUi( this );
	groupLabel = newSelectionBanner();
	verticalLayout->insertWidget( 0, groupLabel );
	
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	
	for ( int i = 0; i < fc->videoTransitions.count(); ++i ) {
		videoFiltersCombo->addItem( fc->videoTransitions[ i ].name );
	}
	
	for ( int i = 0; i < fc->audioTransitions.count(); ++i ) {
		audioFiltersCombo->addItem( fc->audioTransitions[ i ].name );
	}
	
	connect( videoFiltersCombo, SIGNAL(textActivated(const QString&)), this, SLOT(videoFilterActivated(const QString&)) );
	connect( audioFiltersCombo, SIGNAL(textActivated(const QString&)), this, SLOT(audioFilterActivated(const QString&)) );

	// two tabs: the transitions to choose from, and the settings of the one selected in the timeline
	noTransitionLabel = new QLabel( tr("Select a transition in the timeline to change its settings.") );
	noTransitionLabel->setAlignment( Qt::AlignCenter );
	noTransitionLabel->setWordWrap( true );
	verticalLayout->insertWidget( 1, noTransitionLabel, 1 );
	QWidget *settings = new QWidget();
	gridLayout->removeItem( verticalLayout );
	settings->setLayout( verticalLayout );
	tabs = new QTabWidget();
	tabs->addTab( buildLibraryTab(), tr("Library") );
	tabs->addTab( settings, tr("Settings") );
	gridLayout->addWidget( tabs, 0, 0 );
	clipSelected( NULL );
}



QWidget* FxSettingsPage::buildLibraryTab()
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
	return tab;
}



void FxSettingsPage::clipSelected( ClipViewItem *clip )
{
	currentClip = clip;
	// the settings are those of the first one: they are made for all the transitions selected
	int selected = 0;
	if ( clip && clip->scene() && clip->getClip()->getTransition() ) {
		Timeline *timeline = static_cast<Timeline*>( clip->scene() );
		Transition *t = clip->getClip()->getTransition();
		selected = qMax( timeline->filtersSharingSettings( t->getVideoFilter() ).count(), timeline->filtersSharingSettings( t->getAudioFilter() ).count() );
	}
	groupLabel->setText( tr("The settings apply to the %n selected transition(s).", "", selected) );
	groupLabel->setHidden( selected < 2 );
	if ( currentEffectWidget ) {
		delete currentEffectWidget;
		currentEffectWidget = NULL;
		effectWidgetLayout = NULL;
	}
	if ( currentEffectWidgetAudio ) {
		delete currentEffectWidgetAudio;
		currentEffectWidgetAudio = NULL;
		effectWidgetLayoutAudio = NULL;
	}
	
	// the settings of a transition which is selected, the library otherwise
	bool hasTransition = clip && clip->getClip()->getTransition();
	noTransitionLabel->setHidden( hasTransition );
	label->setHidden( !hasTransition );
	label_2->setHidden( !hasTransition );
	videoWidget->setHidden( !hasTransition );
	audioWidget->setHidden( !hasTransition );
	tabs->setCurrentIndex( hasTransition ? 1 : 0 );

	if ( hasTransition ) {
		videoFiltersCombo->setHidden( false );
		audioFiltersCombo->setHidden( false );
		setComboItems( clip->getClip()->getTransition() );
		
		currentEffectWidget = new QWidget();
		currentEffectWidget->setMinimumWidth( 150 );
		effectWidgetLayout = new QGridLayout( currentEffectWidget );
		effectWidgetLayout->setContentsMargins( 0, 0, 0, 0 );
		FilterWidget *fw = new FilterWidget( currentEffectWidget, clip->getClip(), clip->getClip()->getTransition()->getVideoFilter() );
		connect( fw, SIGNAL(updateFrame()), this, SIGNAL(updateFrame()) );
		connect( fw, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)), this, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)) );
		effectWidgetLayout->addWidget( fw, 0, 1 );
		effectWidgetLayout->setRowStretch( 1, 1 );
		videoWidget->setWidget( currentEffectWidget );
		
		currentEffectWidgetAudio = new QWidget();
		currentEffectWidgetAudio->setMinimumWidth( 150 );
		effectWidgetLayoutAudio = new QGridLayout( currentEffectWidgetAudio );
		effectWidgetLayoutAudio->setContentsMargins( 0, 0, 0, 0 );
		fw = new FilterWidget( currentEffectWidgetAudio, clip->getClip(), clip->getClip()->getTransition()->getAudioFilter() );
		connect( fw, SIGNAL(updateFrame()), this, SIGNAL(updateFrame()) );
		connect( fw, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)), this, SIGNAL(paramUndoCommand(QSharedPointer<Filter>,Parameter*,QVariant,QVariant)) );
		effectWidgetLayoutAudio->addWidget( fw, 0, 1 );
		effectWidgetLayoutAudio->setRowStretch( 1, 1 );
		audioWidget->setWidget( currentEffectWidgetAudio );
	}
	else {
		videoFiltersCombo->setHidden( true );
		audioFiltersCombo->setHidden( true );
	}
}



void FxSettingsPage::setComboItems( Transition *t )
{
	for ( int i = 0; i < videoFiltersCombo->count(); ++i ) {
		if ( videoFiltersCombo->itemText( i ) == t->getVideoFilter()->getFilterName() ) {
			videoFiltersCombo->setCurrentIndex( i );
			break;
		}
	}
	for ( int i = 0; i < audioFiltersCombo->count(); ++i ) {
		if ( audioFiltersCombo->itemText( i ) == t->getAudioFilter()->getFilterName() ) {
			audioFiltersCombo->setCurrentIndex( i );
			break;
		}
	}
}



void FxSettingsPage::videoFilterActivated( const QString& text )
{
	if ( !currentClip )
		return;
	Transition *t = currentClip->getClip()->getTransition();
	if ( !t )
		return;

	if ( t->getVideoFilter()->getFilterName() == text )
		return;
	
	emit transitionChanged(currentClip->getClip(), text, true);
}



void FxSettingsPage::audioFilterActivated( const QString& text )
{
	if ( !currentClip )
		return;
	Transition *t = currentClip->getClip()->getTransition();
	if ( !t )
		return;

	if ( t->getAudioFilter()->getFilterName() == text )
		return;
	
	emit transitionChanged(currentClip->getClip(), text, false);
}
