#include <QApplication>
#include <QMenu>
#include <QPainter>
#include <QLineEdit>
#include <QComboBox>
#include <QSlider>
#include <QToolButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QSettings>

#include <movit/resample_effect.h>
#include "engine/movitchain.h"
#include "engine/filtercollection.h"

#include <QGLFramebufferObject>

#include "engine/thumbnailer.h"
#include "gui/projectclipspage.h"
#include "gui/profiledialog.h"
#include "gui/filtersdialog.h"
#include "vfx/titlerenderer.h"
#include "gui/presets.h"



SourceListItem::SortMode SourceListItem::sortMode = SourceListItem::BYNAME;
bool SourceListItem::sortDescending = false;



ProjectSourcesPage::ProjectSourcesPage( Sampler *samp )
	: sampler( samp ),
	activeSource( NULL )
{	
	setupUi( this );
	
	sourceListWidget->setContextMenuPolicy( Qt::CustomContextMenu );
	connect( sourceListWidget, SIGNAL(customContextMenuRequested(const QPoint&)), this, SLOT(sourceItemMenu(const QPoint&)) );
	connect( sourceListWidget, SIGNAL(currentItemChanged(QListWidgetItem*,QListWidgetItem*)), this, SLOT(sourceItemActivated(QListWidgetItem*,QListWidgetItem*)) );
	connect( sourceListWidget, SIGNAL(itemClicked(QListWidgetItem*)), this, SLOT(sourceItemClicked(QListWidgetItem*)) );
	
	//patternsListWidget->setViewMode(QListView::IconMode);
	patternsListWidget->setType("GLSL");
	
	//titlesListWidget->setViewMode(QListView::IconMode);
	titlesListWidget->setType("TITLE");
	buildPresets();
	// like a media: choosing a pattern or a title shows it in the player
	foreach ( SourceListWidget *list, QList<SourceListWidget*>() << patternsListWidget << titlesListWidget << presetsListWidget ) {
		// the keys move the current item; with the mouse, the press does it all, once,
		// even on the item already current
		connect( list, &QListWidget::currentItemChanged, this, [this]( QListWidgetItem *item ){
			if ( QApplication::mouseButtons() == Qt::NoButton )
				previewItem( item );
		} );
		connect( list, &QListWidget::itemPressed, this, [this]( QListWidgetItem *item ){
			previewItem( item );
		} );
	}

	connect( openClipToolButton, SIGNAL(clicked()), this, SIGNAL(openSourcesBtnClicked()) );
	buildToolbar();
}



// above the tabs: the search, what is shown, the sort and the view of the lists
void ProjectSourcesPage::buildToolbar()
{
	QWidget *bar = new QWidget( this );
	QVBoxLayout *rows = new QVBoxLayout( bar );
	rows->setContentsMargins( 6, 6, 6, 2 );
	rows->setSpacing( 4 );

	searchEdit = new QLineEdit( bar );
	searchEdit->setClearButtonEnabled( true );
	searchEdit->setPlaceholderText( tr("Search...") );
	searchEdit->setToolTip( tr("Search by name. Several words must all be found.") );
	rows->addWidget( searchEdit );

	QHBoxLayout *line = new QHBoxLayout();
	line->setSpacing( 4 );
	kindCombo = new QComboBox( bar );
	kindCombo->setToolTip( tr("Kind of medias shown") );
	kindCombo->addItem( tr("All"), SourceListItem::ALLKINDS );
	kindCombo->addItem( tr("Videos"), SourceListItem::VIDEOS );
	kindCombo->addItem( tr("Pictures"), SourceListItem::PICTURES );
	kindCombo->addItem( tr("Sounds"), SourceListItem::SOUNDS );
	kindCombo->addItem( tr("Timelines"), SourceListItem::TIMELINES );
	line->addWidget( kindCombo );

	sortCombo = new QComboBox( bar );
	sortCombo->setToolTip( tr("Sort the medias") );
	sortCombo->addItem( tr("Name"), SourceListItem::BYNAME );
	sortCombo->addItem( tr("Date"), SourceListItem::BYDATE );
	sortCombo->addItem( tr("Duration"), SourceListItem::BYDURATION );
	sortCombo->addItem( tr("File size"), SourceListItem::BYSIZE );
	sortCombo->addItem( tr("Kind"), SourceListItem::BYTYPE );
	sortCombo->addItem( tr("Resolution"), SourceListItem::BYRESOLUTION );
	line->addWidget( sortCombo );

	orderButton = new QToolButton( bar );
	orderButton->setCheckable( true );
	orderButton->setAutoRaise( true );
	orderButton->setFocusPolicy( Qt::NoFocus );
	orderButton->setText( QString::fromUtf8( "\u2191" ) );
	orderButton->setToolTip( tr("Ascending or descending order") );
	line->addWidget( orderButton );

	line->addStretch();
	gridButton = new QToolButton( bar );
	gridButton->setCheckable( true );
	gridButton->setAutoRaise( true );
	gridButton->setFocusPolicy( Qt::NoFocus );
	gridButton->setText( QString::fromUtf8( "\u25A6" ) );
	gridButton->setToolTip( tr("Thumbnails or list") );
	line->addWidget( gridButton );
	sizeSlider = new QSlider( Qt::Horizontal, bar );
	sizeSlider->setRange( 60, 240 );
	sizeSlider->setFixedWidth( 90 );
	sizeSlider->setFocusPolicy( Qt::NoFocus );
	sizeSlider->setToolTip( tr("Size of the thumbnails") );
	line->addWidget( sizeSlider );
	rows->addLayout( line );

	countLabel = new QLabel( bar );
	countLabel->setStyleSheet( "color: gray" );
	rows->addWidget( countLabel );

	QVBoxLayout *main = qobject_cast<QVBoxLayout*>( layout() );
	main->insertWidget( 0, bar );

	QSettings settings;
	gridButton->setChecked( settings.value( "sources/grid", true ).toBool() );
	sizeSlider->setValue( settings.value( "sources/thumbSize", 120 ).toInt() );
	sortCombo->setCurrentIndex( qBound( 0, settings.value( "sources/sort", 0 ).toInt(), sortCombo->count() - 1 ) );
	orderButton->setChecked( settings.value( "sources/descending", false ).toBool() );
	orderButton->setText( QString::fromUtf8( orderButton->isChecked() ? "\u2193" : "\u2191" ) );
	SourceListItem::sortMode = (SourceListItem::SortMode)sortCombo->currentData().toInt();
	SourceListItem::sortDescending = orderButton->isChecked();

	connect( searchEdit, SIGNAL(textChanged(QString)), this, SLOT(applyFilter()) );
	connect( kindCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(applyFilter()) );
	connect( sortCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(applySort()) );
	connect( orderButton, SIGNAL(toggled(bool)), this, SLOT(applySort()) );
	connect( gridButton, SIGNAL(toggled(bool)), this, SLOT(applyView()) );
	connect( sizeSlider, SIGNAL(valueChanged(int)), this, SLOT(applyView()) );
	connect( tabWidget, SIGNAL(currentChanged(int)), this, SLOT(currentTabChanged()) );
	applyView();
	currentTabChanged();
}



SourceListWidget* ProjectSourcesPage::currentList()
{
	QWidget *tab = tabWidget->currentWidget();
	return tab ? tab->findChild<SourceListWidget*>() : NULL;
}



// the sort and the kind are those of the medias only
void ProjectSourcesPage::currentTabChanged()
{
	bool medias = currentList() == sourceListWidget;
	kindCombo->setEnabled( medias );
	sortCombo->setEnabled( medias );
	orderButton->setEnabled( medias );
	applyFilter();
}



// whether the search and the kind let the item be seen
bool ProjectSourcesPage::matches( QListWidgetItem *item, bool medias )
{
	const QStringList words = searchEdit->text().simplified().split( ' ', QString::SkipEmptyParts );
	SourceListItem *source = dynamic_cast<SourceListItem*>( item );
	QString text = source && medias ? source->getName() + " " + source->toolTip() : item->text();
	foreach ( const QString &word, words ) {
		if ( !text.contains( word, Qt::CaseInsensitive ) )
			return false;
	}
	// the presets are also seen by their category
	if ( item->listWidget() == presetsListWidget && presetCategory->currentData().toInt() != ALLPRESETS ) {
		int shown = presetCategory->currentData().toInt();
		if ( shown == MYPRESETS ? !presets.value( presetsListWidget->row( item ) ).user : presets.value( presetsListWidget->row( item ) ).category != shown )
			return false;
	}
	const int kind = kindCombo->currentData().toInt();
	return !( medias && kind != SourceListItem::ALLKINDS && source && source->kind() != kind );
}



void ProjectSourcesPage::updateCount()
{
	SourceListWidget *list = currentList();
	if ( !list )
		return;
	int shown = 0;
	for ( int i = 0; i < list->count(); ++i )
		shown += list->item( i )->isHidden() ? 0 : 1;
	countLabel->setText( shown == list->count() ? tr("%1 items").arg( list->count() ) : tr("%1 of %2").arg( shown ).arg( list->count() ) );
}



void ProjectSourcesPage::applyFilter()
{
	foreach ( SourceListWidget *list, allLists() ) {
		for ( int i = 0; i < list->count(); ++i ) {
			QListWidgetItem *item = list->item( i );
			bool shown = matches( item, list == sourceListWidget );
			item->setHidden( !shown );
			// a hidden source must not be moved or added without being seen
			if ( !shown && item->isSelected() )
				item->setSelected( false );
		}
	}
	updateCount();
}



void ProjectSourcesPage::applySort()
{
	SourceListItem::sortMode = (SourceListItem::SortMode)sortCombo->currentData().toInt();
	SourceListItem::sortDescending = orderButton->isChecked();
	orderButton->setText( QString::fromUtf8( orderButton->isChecked() ? "\u2193" : "\u2191" ) );
	QSettings settings;
	settings.setValue( "sources/sort", sortCombo->currentIndex() );
	settings.setValue( "sources/descending", orderButton->isChecked() );
	// the order of the list is the one the sources are dragged by
	sourceListWidget->sortItems( Qt::AscendingOrder );
	if ( sourceListWidget->currentItem() )
		sourceListWidget->scrollToItem( sourceListWidget->currentItem() );
}



void ProjectSourcesPage::applyView()
{
	const bool grid = gridButton->isChecked();
	const int w = sizeSlider->value(), h = qRound( w * ICONSIZEHEIGHT / ICONSIZEWIDTH ) + 4;
	QSettings settings;
	settings.setValue( "sources/grid", grid );
	settings.setValue( "sources/thumbSize", w );
	foreach ( SourceListWidget *list, allLists() ) {
		list->setIconSize( QSize( w + 4, h ) );
		if ( grid ) {
			list->setViewMode( QListView::IconMode );
			list->setMovement( QListView::Static );
			list->setResizeMode( QListView::Adjust );
			list->setWordWrap( true );
			list->setUniformItemSizes( true );
			list->setSpacing( 4 );
			// the room of a name of two lines under the thumbnail
			list->setGridSize( QSize( w + 20, h + 2 * list->fontMetrics().lineSpacing() + 14 ) );
		}
		else {
			list->setViewMode( QListView::ListMode );
			list->setMovement( QListView::Static );
			list->setGridSize( QSize() );
			list->setSpacing( 1 );
			list->setWordWrap( false );
			list->setUniformItemSizes( false );
		}
	}
}



void ProjectSourcesPage::populateBuiltins()
{
	patternsBuiltins["GLSL_Blank"] = tr("Blank");
	patternsBuiltins["GLSL_OpticalFiber"] = tr("OpticalFiber");
	patternsBuiltins["GLSL_LaserGrid"] = tr("LaserGrid");
	patternsBuiltins["GLSL_Warp"] = tr("Warp");
	patternsBuiltins["GLSL_Warp2"] = tr("Warp2");
	patternsBuiltins["GLSL_Clouds"] = tr("Clouds");
	patternsBuiltins["GLSL_Chladni"] = tr("Chladni figures");
	patternsBuiltins["GLSL_Caustics"] = tr("Caustics");
	patternsBuiltins["GLSL_Marbling"] = tr("Marbling");
	patternsBuiltins["GLSL_MeshGradient"] = tr("Fluid gradient");
	patternsBuiltins["GLSL_Magma"] = tr("Magma");
	patternsBuiltins["GLSL_Bokeh"] = tr("Bokeh");
	patternsBuiltins["GLSL_OilSlick"] = tr("Oil on water");
	patternsBuiltins["GLSL_Ink"] = tr("Ink in water");
	patternsBuiltins["GLSL_LightRays"] = tr("Light rays in dust");
	patternsBuiltins["GLSL_ColorBars"] = tr("Color bars");
	patternsBuiltins["GLSL_ZonePlate"] = tr("Zone plate");
	patternsBuiltins["GLSL_Siemens"] = tr("Siemens star");
	
	QMapIterator<QString, QString> pb(patternsBuiltins);
	while (pb.hasNext()) {
		pb.next();
		emit requestBuiltinThumb(pb.key(), InputBase::GLSL);
	}
	

	populateTitles();
	populatePresets();
}



QList<SourceListWidget*> ProjectSourcesPage::allLists()
{
	return QList<SourceListWidget*>() << sourceListWidget << patternsListWidget << titlesListWidget << presetsListWidget;
}



// the tab of the presets: the category above the list
void ProjectSourcesPage::buildPresets()
{
	QWidget *tab = new QWidget( tabWidget );
	QVBoxLayout *box = new QVBoxLayout( tab );
	presetCategory = new QComboBox( tab );
	presetCategory->setToolTip( tr("Category of presets shown") );
	presetCategory->addItem( tr("All presets"), ALLPRESETS );
	for ( int c = 0; c < Preset::CATEGORYCOUNT; ++c )
		presetCategory->addItem( Preset::categoryName( c ), c );
	presetCategory->addItem( tr("My presets"), MYPRESETS );
	box->addWidget( presetCategory );

	presetsListWidget = new SourceListWidget( tab );
	presetsListWidget->setObjectName( "presetsListWidget" );
	presetsListWidget->setType( "PRESET" );
	presetsListWidget->setFocusPolicy( Qt::NoFocus );
	presetsListWidget->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
	presetsListWidget->setTextElideMode( Qt::ElideRight );
	// a dragged preset is identified by its row
	presetsListWidget->setSortingEnabled( false );
	presetsListWidget->setContextMenuPolicy( Qt::CustomContextMenu );
	box->addWidget( presetsListWidget );
	tabWidget->addTab( tab, QIcon( ":/toolbar/icons/text.png" ), tr("Presets") );

	connect( presetCategory, SIGNAL(currentIndexChanged(int)), this, SLOT(applyFilter()) );
	connect( presetsListWidget, SIGNAL(customContextMenuRequested(const QPoint&)), this, SLOT(presetItemMenu(const QPoint&)) );
}



// one item per preset, the ones of the application then the ones of the user
void ProjectSourcesPage::populatePresets()
{
	presets = Preset::all();
	presetsListWidget->clear();
	foreach ( const Preset &preset, presets ) {
		QImage icon = preset.thumbnail( ICONSIZEWIDTH * 2, ICONSIZEHEIGHT * 2 );
		QListWidgetItem *it = new QListWidgetItem( QPixmap::fromImage( icon ), preset.displayName() );
		it->setToolTip( preset.user ? tr("%1 (my presets)").arg( Preset::categoryName( preset.category ) ) : Preset::categoryName( preset.category ) );
		presetsListWidget->addItem( it );
	}
	applyFilter();
}



Preset ProjectSourcesPage::presetAt( int row ) const
{
	return presets.value( row );
}



void ProjectSourcesPage::presetItemMenu( const QPoint &pos )
{
	QListWidgetItem *item = presetsListWidget->itemAt( pos );
	if ( !item )
		return;
	Preset preset = presetAt( presetsListWidget->row( item ) );
	QMenu menu;
	QAction *remove = menu.addAction( tr("Delete the preset") );
	// the ones of the application are not the user's to delete
	remove->setEnabled( preset.user );
	if ( menu.exec( QCursor::pos() ) == remove && Preset::remove( preset ) )
		populatePresets();
}



// one item per ready made title, in the order of the presets
void ProjectSourcesPage::populateTitles()
{
	QStringList names;
	names << tr("Name with accent bar") << tr("Name in boxes") << tr("Underlined name") << tr("Centered title")
		<< tr("Typewriter") << tr("Flying letters") << tr("Decoding") << tr("Drawn outline") << tr("Bouncing letters") << tr("Scrolling ticker") << tr("Counter") << tr("Rolling credits") << tr("Subtitles (.srt)");
	// a dragged title is identified by its row: it must stay the number of the preset
	titlesListWidget->setSortingEnabled( false );
	titlesListWidget->clear();
	for ( int preset = 0; preset < TitleSpec::PRESETCOUNT; ++preset ) {
		// the title as it looks once shown, over a dark background
		QRect area;
		QRectF layout;
		TitleSpec spec = TitleSpec::preset( preset );
		spec.caption = tr("Subtitle of the video");
		// the credits are shown halfway through their scroll
		QImage title = TitleRenderer::render( spec, 640, 360, 1.0, 2.5, 5.0, area, layout );
		QImage icon( 640, 360, QImage::Format_RGB32 );
		icon.fill( QColor( 55, 60, 70 ) );
		QPainter p( &icon );
		p.drawImage( area.topLeft(), title );
		p.end();
		// lower thirds and subtitles are small in a whole frame: zoom on them
		if ( spec.style == TitleSpec::SUBTITLES )
			icon = icon.copy( 160, 180, 320, 180 );
		else if ( spec.style == TitleSpec::TICKER )
			icon = icon.copy( 0, 180, 640, 180 );
		else if ( spec.style != TitleSpec::CENTERED && spec.style != TitleSpec::COUNTER && spec.style != TitleSpec::CREDITS )
			icon = icon.copy( 0, 180, 320, 180 );
		QListWidgetItem *it = new QListWidgetItem( QPixmap::fromImage( icon.scaled( ICONSIZEWIDTH * 2, ICONSIZEHEIGHT * 2,
			Qt::IgnoreAspectRatio, Qt::SmoothTransformation ) ), names[preset] );
		titlesListWidget->addItem( it );
	}
	applyFilter();
}



Source* ProjectSourcesPage::getBlankSource()
{
	for ( int i = 0; i < patternsListWidget->count(); ++i ) {
		SourceListItem *it = (SourceListItem*)patternsListWidget->item( i );
		if ( it->getSource()->getFileName() == "GLSL_Blank" )
			return it->getSource();
	}
	return NULL;
}



void ProjectSourcesPage::addBuiltin( QString name, QPixmap pix )
{
	if ( name.startsWith("GLSL_")) {
		InputGLSL input;
		Profile p;
		input.probe(name, &p);
		SourceListItem *it = new SourceListItem( pix, new Source(InputBase::GLSL, name, p, patternsBuiltins[name]) );
		patternsListWidget->addItem( it );
		it->setHidden( !matches( it, false ) );
		updateCount();
	}
}



void ProjectSourcesPage::addSource( QPixmap pix, Source *src )
{
	SourceListItem *it = new SourceListItem( pix, src );
	it->setSortedByMode( true );
	sourceListWidget->addItem( it );
	it->setHidden( !matches( it, true ) );
	updateCount();
}



bool ProjectSourcesPage::exists( QString name )
{
	for ( int j = 0; j < sourceListWidget->count(); ++j ) {
		SourceListItem *clip = (SourceListItem*)sourceListWidget->item( j );
		if ( clip->getFileName() == name )
			return true;
	}
	return false;
}



QList<Source*> ProjectSourcesPage::getAllSources(bool withBuiltins)
{
	QList<Source*> list;
	for ( int i = 0; i < sourceListWidget->count(); ++i ) {
		SourceListItem *it = (SourceListItem*)sourceListWidget->item( i );
		list.append( it->getSource() );
	}
	if (withBuiltins) {
		list.append(getBuiltinSources());
	}
	
	return list;
}



QList<Source*> ProjectSourcesPage::getBuiltinSources()
{
	QList<Source*> list;

	for ( int i = 0; i < patternsListWidget->count(); ++i ) {
		SourceListItem *it = (SourceListItem*)patternsListWidget->item( i );
		list.append( it->getSource() );
	}
	return list;
}



void ProjectSourcesPage::clearAllSources()
{
	for ( int i = 0; i < sourceListWidget->count(); ++i ) {
		SourceListItem *it = (SourceListItem*)sourceListWidget->item( i );
		it->getSource()->release();
	}
	activeSource = NULL;
	sourceListWidget->clear();
	applyFilter();
}



Source* ProjectSourcesPage::getSource( int index, const QString &filename )
{
	SourceListWidget *s;
	if (filename == "GLSL") {
		s = patternsListWidget;
	}
	else {
		s = sourceListWidget;
	}
	if ( index < 0 || index > s->count() - 1 )
		return NULL;
	SourceListItem *it = (SourceListItem*)s->item( index );
	if ( !it )
		return NULL;
	/*if ( it->getSource()->getFileName() != filename )
		return NULL;*/
	
	return it->getSource();
}



QList<Source*> ProjectSourcesPage::getSelectedSources()
{
	QList<QListWidgetItem*> list = sourceListWidget->selectedItems();
	QList<Source*> res;
	for (int i = 0; i < list.count(); ++i) {
		SourceListItem *it = (SourceListItem*)list.at(i);
		res.append(it->getSource());
	}
	return res;
}


QMimeData* ProjectSourcesPage::activeSourceMimeData()
{
	QMimeData *data = new QMimeData();
	data->setData( MIMETYPESOURCE, QString( "%1 source" ).arg( sourceListWidget->row( activeSource ) ).toLatin1() );
	return data;
}



QPixmap ProjectSourcesPage::activeSourcePixmap()
{
	return activeSource->icon().pixmap( sourceListWidget->iconSize() );
}



void ProjectSourcesPage::sourceItemActivated( QListWidgetItem *item, QListWidgetItem *prev )
{
	Q_UNUSED( prev );
	if ( !item )
		return;

	SourceListItem *it = (SourceListItem*)item;
	activeSource = it;
	emit sourceActivated();
}



// of the selected sources
void ProjectSourcesPage::clearInOutPoints()
{
	foreach ( QListWidgetItem *item, sourceListWidget->selectedItems() ) {
		SourceListItem *it = (SourceListItem*)item;
		it->getSource()->clearInOutPoints();
	}
	emit inOutPointsCleared();
}



void ProjectSourcesPage::previewItem( QListWidgetItem *item )
{
	if ( !item )
		return;
	if ( item->listWidget() == patternsListWidget )
		emit patternPreviewed( ((SourceListItem*)item)->getSource() );
	else if ( item->listWidget() == presetsListWidget )
		emit presetPreviewed( presetsListWidget->row( item ) );
	else
		emit titlePreviewed( titlesListWidget->row( item ) );
}



// clicking the source already selected does not change the selection
void ProjectSourcesPage::sourceItemClicked( QListWidgetItem *item )
{
	if ( item && item == activeSource )
		emit activeSourceClicked();
}



void ProjectSourcesPage::sourceItemMenu( const QPoint &pos )
{
	SourceListItem *item = (SourceListItem*)sourceListWidget->itemAt( pos );
	if ( !item )
		return;
	
	QMenu menu;
	if (sourceListWidget->selectedItems().count() > 1) {
		menu.addAction( tr("Add selection to track..."), this, SIGNAL(addSelectionToTimeline()) );
	}
	// of the source which was clicked, not of the one which is current when several are selected
	Source *clicked = item->getSource();
	menu.addAction( tr("Source properties"), this, [this, clicked](){ showSourcePropertiesOf( clicked ); } );
	foreach ( Source *source, getSelectedSources() << item->getSource() ) {
		if ( source->isTrimmed() ) {
			menu.addAction( tr("Clear in and out points"), this, SLOT(clearInOutPoints()) );
			break;
		}
	}
	//menu.addAction( tr("Filters..."), this, SLOT(showSourceFilters()) );
	menu.exec( QCursor::pos() );
}



void ProjectSourcesPage::showSourceProperties()
{
	SourceListItem *item = (SourceListItem*)sourceListWidget->currentItem();

	if ( !item )
		return;

	showSourcePropertiesOf( item->getSource() );
}



void ProjectSourcesPage::showSourcePropertiesOf( Source *source )
{
	ProfileDialog box( this, source );
	box.move( QCursor::pos() );
	if ( box.exec() != QDialog::Accepted )
		return;
	Profile values;
	int forced = box.overrides( values );
	// nothing to read again if nothing changes
	const Profile &used = source->getProfile();
	if ( forced == used.getVideoForced() && (!forced || (qFuzzyCompare( values.getVideoSAR(), used.getVideoSAR() )
		&& values.getVideoInterlaced() == used.getVideoInterlaced() && values.getVideoTopFieldFirst() == used.getVideoTopFieldFirst()
		&& values.getVideoColorSpace() == used.getVideoColorSpace() && values.getVideoColorPrimaries() == used.getVideoColorPrimaries()
		&& values.getVideoGammaCurve() == used.getVideoGammaCurve() && values.getVideoColorFullRange() == used.getVideoColorFullRange())) )
		return;
	sampler->setSourceOverrides( source, forced, values );
	emit sourcePropertiesChanged( source );
}



void ProjectSourcesPage::showSourceFilters()
{
	SourceListItem *item = (SourceListItem*)sourceListWidget->currentItem();
	if ( !item )
		return;
	
	FiltersDialog( this, item->getSource(), sampler ).exec();
}
