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
	void closeEditor() { editorQuit(); }

public slots:
	void filtersDeleted( Clip *c, QList< QSharedPointer<Filter> > filters );
	void ovdUpdate( QList<OVDUpdateMessage> msg );
	void setCursorPos( double pts, bool isPlaying );

private slots:
	void removeGraph();
	void editorQuit();
	void viewScrolled( int value );
	void paramRowChanged( int row );
	void paramItemChanged( QListWidgetItem *item );
	void typeButtonClicked( int type );
	void previousKey() { animItem->gotoKey( -1 ); }
	void nextKey() { animItem->gotoKey( 1 ); }
	void deleteKeyAtCursor() { animItem->deleteKeyAtCursor(); }
	void keyTypeChanged( int type );

private:
	void fillParamList( FilterWidget *f, Parameter *active );
	void clearParamList();
	void updateGhosts();
	void setupTypeButtons();
	void showKeyType( int type );

	AnimScene *animScene;
	AnimItem *animItem;
	QListWidget *paramList;
	QToolButton *typeButtons[5]; // same order as typeButtonTypes
	int shownType; // interpolation of the selected key, -1 if none
	FilterWidget *currentFilterWidget;
	QList<Parameter*> listParams; // the parameters of paramList, same order

signals:
	void ovdValueChanged(ParameterWidget*);
	void quitEditor();
	void hovered( int );
	void updateFrame();
	void seekTo( double pts );
	void animUndoCommand( QSharedPointer<Filter>, QList<AnimationChange>, bool );
};

#endif // ANIMEDITOR_H
