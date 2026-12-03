#ifndef ANIMEDITOR_H
#define ANIMEDITOR_H

#include <QWidget>
#include <QListWidget>

#include "ui_animeditor.h"
#include "animation/animscene.h"



class AnimEditor : public QWidget, private Ui::EditorAnim
{
	Q_OBJECT
public:
	AnimEditor( QWidget *parent );

	void setCurrentParam( FilterWidget *f, ParameterWidget *pw, Parameter *p );
	bool refreshParam( Parameter *p );
	void setFrameDuration( double d );

public slots:
	void filterDeleted( Clip *c, QSharedPointer<Filter> f );
	void ovdUpdate( QList<OVDUpdateMessage> msg );
	void setCursorPos( double pts, bool isPlaying );

private slots:
	void removeGraph();
	void editorQuit();
	void paramRowChanged( int row );
	void paramItemChanged( QListWidgetItem *item );

private:
	void fillParamList( FilterWidget *f, Parameter *active );
	void clearParamList();
	void updateGhosts();

	AnimScene *animScene;
	AnimItem *animItem;
	QListWidget *paramList;
	FilterWidget *currentFilterWidget;
	QList<Parameter*> listParams; // the parameters of paramList, same order

signals:
	void ovdValueChanged(ParameterWidget*);
	void quitEditor();
	void updateFrame();
	void seekTo( double pts );
	void animUndoCommand( QSharedPointer<Filter>, QList<AnimationChange>, bool );
};

#endif // ANIMEDITOR_H
