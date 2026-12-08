#include <QMenu>
#include <QPainter>

#include <movit/resample_effect.h>
#include "engine/movitchain.h"
#include "engine/filtercollection.h"

#include <QGLFramebufferObject>

#include "engine/thumbnailer.h"
#include "gui/projectclipspage.h"
#include "gui/profiledialog.h"
#include "gui/filtersdialog.h"
#include "vfx/titlerenderer.h"



ProjectSourcesPage::ProjectSourcesPage( Sampler *samp )
	: sampler( samp ),
	activeSource( NULL )
{	
	setupUi( this );
	
	sourceListWidget->setIconSize( QSize( ICONSIZEWIDTH + 4, ICONSIZEHEIGHT + 4 ) );
	sourceListWidget->setContextMenuPolicy( Qt::CustomContextMenu );
	connect( sourceListWidget, SIGNAL(customContextMenuRequested(const QPoint&)), this, SLOT(sourceItemMenu(const QPoint&)) );
	connect( sourceListWidget, SIGNAL(currentItemChanged(QListWidgetItem*,QListWidgetItem*)), this, SLOT(sourceItemActivated(QListWidgetItem*,QListWidgetItem*)) );
	connect( sourceListWidget, SIGNAL(itemClicked(QListWidgetItem*)), this, SLOT(sourceItemClicked(QListWidgetItem*)) );
	
	//patternsListWidget->setViewMode(QListView::IconMode);
	patternsListWidget->setType("GLSL");
	patternsListWidget->setIconSize( QSize( ICONSIZEWIDTH + 4, ICONSIZEHEIGHT + 4 ) );
	
	//titlesListWidget->setViewMode(QListView::IconMode);
	titlesListWidget->setType("TITLE");
	titlesListWidget->setIconSize( QSize( ICONSIZEWIDTH + 4, ICONSIZEHEIGHT + 4 ) );

	connect( openClipToolButton, SIGNAL(clicked()), this, SIGNAL(openSourcesBtnClicked()) );
}



void ProjectSourcesPage::populateBuiltins()
{
	patternsBuiltins["GLSL_Blank"] = tr("Blank");
	patternsBuiltins["GLSL_OpticalFiber"] = tr("OpticalFiber");
	patternsBuiltins["GLSL_LaserGrid"] = tr("LaserGrid");
	patternsBuiltins["GLSL_Warp"] = tr("Warp");
	patternsBuiltins["GLSL_Warp2"] = tr("Warp2");
	patternsBuiltins["GLSL_Clouds"] = tr("Clouds");
	
	QMapIterator<QString, QString> pb(patternsBuiltins);
	while (pb.hasNext()) {
		pb.next();
		emit requestBuiltinThumb(pb.key(), InputBase::GLSL);
	}
	

	populateTitles();
}



// one item per ready made title, in the order of the presets
void ProjectSourcesPage::populateTitles()
{
	QStringList names;
	names << tr("Name with accent bar") << tr("Name in boxes") << tr("Underlined name") << tr("Centered title")
		<< tr("Typewriter") << tr("Rolling credits") << tr("Subtitles (.srt)");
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
		else if ( spec.style != TitleSpec::CENTERED && spec.style != TitleSpec::CREDITS )
			icon = icon.copy( 0, 180, 320, 180 );
		QListWidgetItem *it = new QListWidgetItem( QPixmap::fromImage( icon.scaled( ICONSIZEWIDTH, ICONSIZEHEIGHT,
			Qt::IgnoreAspectRatio, Qt::SmoothTransformation ) ), names[preset] );
		titlesListWidget->addItem( it );
	}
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
	}
}



void ProjectSourcesPage::addSource( QPixmap pix, Source *src )
{
	SourceListItem *it = new SourceListItem( pix, src );
	sourceListWidget->addItem( it );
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
