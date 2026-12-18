#ifndef FXSETTINGSPAGE_H
#define FXSETTINGSPAGE_H

#include <QLabel>
#include <QTabWidget>
#include <QWidget>

#include "timeline/clipviewitem.h"
#include "ui_fxsettingspage.h"



class FxSettingsPage : public QWidget, private Ui::StackFxSettings
{
	Q_OBJECT
public:
	FxSettingsPage();

public slots:
	void clipSelected( ClipViewItem *clip );
	
private slots:
	void videoFilterActivated( const QString& text );
	void audioFilterActivated( const QString& text );

private:
	void setComboItems( Transition *t );
	// the transitions to see and to drag onto the cuts of the timeline
	QWidget* buildLibraryTab();
	
	QWidget *currentEffectWidget;
	QGridLayout *effectWidgetLayout;
	
	QWidget *currentEffectWidgetAudio;
	QGridLayout *effectWidgetLayoutAudio;
	
	ClipViewItem *currentClip;
	QLabel *groupLabel, *noTransitionLabel;
	QTabWidget *tabs;
	
signals:
	void updateFrame();
	void transitionDemoRequested( QString identifier, QString name, bool video );
	void paramUndoCommand(QSharedPointer<Filter>, Parameter*, QVariant, QVariant);
	void transitionChanged(Clip *clip, QString newFilter, bool isVideo);
};
#endif // FXSETTINGSPAGE_H