#ifndef PROJECTCLIPSPAGE_H
#define PROJECTCLIPSPAGE_H

#include <QPixmap>
#include <QListWidgetItem>
#include <QFileInfo>
#include <QTime>
#include <QMimeData>
#include <QCollator>
#include <QDateTime>

#include "ui_projectclipspage.h"

#include "engine/source.h"
#include "engine/cut.h"
#include "engine/sampler.h"
#include "gui/mimetypes.h"
#include "gui/presets.h"

#define THUMBHEIGHT 60.



class QLineEdit;
class QComboBox;
class QSlider;
class QToolButton;
class QLabel;



class SourceListItem : public QListWidgetItem
{
public:
	// how the list of the medias is sorted
	enum SortMode { BYNAME, BYDATE, BYDURATION, BYSIZE, BYTYPE, BYRESOLUTION };
	// what is shown of the medias
	enum Kind { ALLKINDS, VIDEOS, PICTURES, SOUNDS, TIMELINES };
	static SortMode sortMode;
	static bool sortDescending;

	SourceListItem( QPixmap pix, Source *src ) : QListWidgetItem(),
		source( src ) // takes ownership of src.
	{
		Profile p = source->getProfile();
		int hours, mins, secs;
		secs = p.getStreamDuration() / MICROSECOND;
		mins = secs / 60;
		secs %= 60;
		hours = mins / 60;
		mins %= 60;
		QString text;
		switch (source->getType()) {
			case InputBase::GLSL:
				text = source->getDisplayName();
				break;
			default:
				text = QFileInfo( source->getFileName() ).fileName() + "\n" + QTime( hours, mins, secs ).toString("hh:mm:ss");
				break;
		}
		setText( text );
		setIcon( pix );
		currentPts = 0;
		if ( source->getType() != InputBase::GLSL ) {
			QFileInfo info( source->getFileName() );
			name = info.fileName();
			QString tip = source->getType() == InputBase::TIMELINE ? source->getDisplayName() : info.absoluteFilePath();
			if ( p.hasVideo() )
				tip += "\n" + QString( "%1 x %2" ).arg( p.getVideoWidth() ).arg( p.getVideoHeight() );
			if ( source->isTimed() )
				tip += "\n" + QTime( hours, mins, secs ).toString("hh:mm:ss");
			if ( source->getSize() > 0 )
				tip += "\n" + QString( "%1 MB" ).arg( source->getSize() / 1048576.0, 0, 'f', 1 );
			setToolTip( tip );
			modified = info.lastModified();
			if ( source->getType() == InputBase::TIMELINE )
				name = source->getDisplayName();
		}
		else
			name = source->getDisplayName();
	}

	// the sort of the list, in the order wanted
	bool operator<( const QListWidgetItem &other ) const
	{
		const SourceListItem *o = dynamic_cast<const SourceListItem*>( &other );
		if ( !o || !sortedByMode )
			return QListWidgetItem::operator<( other );
		int c = 0;
		const Profile &a = source->getProfile(), &b = o->source->getProfile();
		switch ( sortMode ) {
			case BYDATE:
				c = modified < o->modified ? -1 : modified > o->modified ? 1 : 0;
				break;
			case BYDURATION:
				c = a.getStreamDuration() < b.getStreamDuration() ? -1 : a.getStreamDuration() > b.getStreamDuration() ? 1 : 0;
				break;
			case BYSIZE:
				c = source->getSize() < o->source->getSize() ? -1 : source->getSize() > o->source->getSize() ? 1 : 0;
				break;
			case BYTYPE:
				c = kind() - o->kind();
				break;
			case BYRESOLUTION: {
				qint64 pa = (qint64)a.getVideoWidth() * a.getVideoHeight(), pb = (qint64)b.getVideoWidth() * b.getVideoHeight();
				c = pa < pb ? -1 : pa > pb ? 1 : 0;
				break;
			}
			default:
				break;
		}
		if ( c == 0 ) {
			// the numbers of the names are compared as numbers: IMG_2 before IMG_10
			QCollator collator;
			collator.setNumericMode( true );
			collator.setCaseSensitivity( Qt::CaseInsensitive );
			c = collator.compare( name, o->name );
			if ( sortDescending && sortMode != BYNAME )
				c = -c;
		}
		return sortDescending ? c > 0 : c < 0;
	}

	Kind kind() const
	{
		switch ( source->getType() ) {
			case InputBase::IMAGE:
				return PICTURES;
			case InputBase::TIMELINE:
				return TIMELINES;
			default:
				return source->getProfile().hasVideo() ? VIDEOS : SOUNDS;
		}
	}

	const QString & getName() const { return name; }
	// the medias are sorted as the user wants, the others by name
	void setSortedByMode( bool b ) { sortedByMode = b; }

	const QString & getFileName() { return source->getFileName(); }
	const Profile & getProfile() { return source->getProfile(); }
	void setCurrentPts( double d ) { currentPts = d; }
	double getCurrentPts() { return currentPts; }
	Source* getSource() { return source; }
	
	void setPixmap( QPixmap pix ) {
		setIcon(pix);
	}
	
private:
	Source *source;
	double currentPts;
	QString name;
	QDateTime modified;
	bool sortedByMode = false;
};



class ProjectSourcesPage : public QWidget, private Ui::StackProjectClips
{
	Q_OBJECT
public:
	ProjectSourcesPage( Sampler *samp );
	
	bool exists( QString name );
	void clearAllSources();
	QList<Source*> getAllSources(bool withBuiltins = true);
	QList<Source*> getBuiltinSources();
	Source* getSource( int index, const QString &filename );
	// the transparent source the titles are made of
	Source* getBlankSource();
	QList<Source*> getSelectedSources();
	void addSource( QPixmap pix, Source *src );
	void addBuiltin( QString name, QPixmap pix );
	
	void populateBuiltins();
	// the presets, again: one has been saved or deleted
	void populatePresets();
	Preset presetAt( int row ) const;
	
	bool hasActiveSource() { return activeSource != NULL; }
	Source *sourceActiveSource() { return activeSource->getSource(); }
	double currentPtsActiveSource() { return activeSource->getCurrentPts(); }
	void activeSourceSetCurrentPts( double d ) { activeSource->setCurrentPts( d ); }
	// drag and drop of the active source, as from the list; the caller owns it
	QMimeData* activeSourceMimeData();
	QPixmap activeSourcePixmap();
	Profile activeSourceGetProfile() { return activeSource->getProfile(); }

private slots:
	void applyFilter();
	void applySort();
	void applyView();
	void currentTabChanged();
	void sourceItemMenu( const QPoint &pos );
	void presetItemMenu( const QPoint &pos );
	void sourceItemActivated( QListWidgetItem *item, QListWidgetItem *prev );
	void sourceItemClicked( QListWidgetItem *item );
	void showSourceProperties();
	void showSourcePropertiesOf( Source *source );
	void showSourceFilters();
	void clearInOutPoints();

signals:
	void sourceActivated();
	// the source already selected has been clicked
	void activeSourceClicked();
	// a pattern, or a ready made title by its preset, is chosen to be seen
	void patternPreviewed( Source *source );
	void titlePreviewed( int preset );
	// a preset is chosen to be seen, by its row
	void presetPreviewed( int row );
	void inOutPointsCleared();
	void sourcePropertiesChanged( Source *source );
	void openSourcesBtnClicked();
	void addSelectionToTimeline();
	void requestBuiltinThumb(QString, int);

private:
	Sampler *sampler;
	SourceListItem *activeSource;
	void previewItem( QListWidgetItem *item );
	
	QMap<QString,QString> patternsBuiltins;
	// the search, the sort and the view of the lists
	QLineEdit *searchEdit;
	QComboBox *kindCombo, *sortCombo;
	QToolButton *orderButton, *gridButton;
	QSlider *sizeSlider;
	QLabel *countLabel;
	void buildToolbar();
	bool matches( QListWidgetItem *item, bool medias );
	void updateCount();
	SourceListWidget* currentList();
	void setupList( SourceListWidget *list );
	void populateTitles();

	enum { ALLPRESETS = -1, MYPRESETS = 100 };
	SourceListWidget *presetsListWidget;
	QComboBox *presetCategory;
	QList<Preset> presets;
	void buildPresets();
	QList<SourceListWidget*> allLists();
};
#endif // PROJECTCLIPSPAGE_H
