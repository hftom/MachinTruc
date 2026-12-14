#ifndef FXPAGE_H
#define FXPAGE_H

#include <QWidget>

#include "ui_fxpage.h"
#include "timeline/clipviewitem.h"
#include "gui/filter/filterwidget.h"
#include "graph.h"



class FxPage : public QWidget, private Ui::StackFx
{
	Q_OBJECT
public:
	FxPage();
	QSplitter* getVideoSplitter() { return videoSplitter; }
	QSplitter* getVideoGraphSplitter() { return videoGraphSplitter; }
	QSplitter* getAudioSplitter() { return audioSplitter; }
	QSplitter* getAudioGraphSplitter() { return audioGraphSplitter; }
	// whether this widget is the effects of the clip or their settings
	bool isEffectsArea( QWidget *widget ) const;
	// the Delete key is for the effects, instead of the clips
	void setHasKeys( bool b );
	bool hasKeys() const;
	void deleteSelected();
	
public slots:
	void clipSelected( ClipViewItem *clip );
	
private:
	int sharedWith( Clip *clip, QSharedPointer<Filter> f );
	void buildTransitionsTab();
	QWidget *transitionsTab;

private slots:
	void tabChanged( int index );
	void videoFilterSelected( Clip *c, int index );
	void audioFilterSelected( Clip *c, int index );
	void showVideoEffect( int index );
	void showAudioEffect( int index );

private:
	QWidget *currentEffectsWidget;
	QGridLayout *effectsWidgetLayout;
	
	QWidget *currentEffectsWidgetAudio;
	QGridLayout *effectsWidgetLayoutAudio;
	
	Graph *videoGraph;
	Graph *audioGraph;
	
signals:
	void filtersDeleted( Clip*, QList< QSharedPointer<Filter> > );
	void filterAdded( ClipViewItem*, QString, int );
	void filterReordered( Clip *c, bool video, int index, int newIndex );
	void filtersBypassed( Clip*, QList< QSharedPointer<Filter> >, bool bypass );
	void filterCopy(QList< QSharedPointer<Filter> >, bool isAudio);
	void editAnimation( FilterWidget*, ParameterWidget*, Parameter* );
	void updateFrame();
	void showEffect( bool isVideo, int index );
	void currentFilterChanged( int );
	// an effect of the lists has been clicked
	void demoRequested( QString identifier, QString name );
	// a transition of the third tab has been clicked
	void transitionDemoRequested( QString identifier, QString name, bool video );
	void compileShaderRequest( ThumbRequest );
	void paramUndoCommand(QSharedPointer<Filter>, Parameter*, QVariant, QVariant);
	
	void ovdValueChanged(ParameterWidget*);
};

#endif // FXPAGE_H