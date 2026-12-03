#include <QMessageBox>
#include <QPixmap>

#include "animeditor.h"



// colors of the curves of the parameters which aren't edited
static const QColor curveColors[] = { QColor(128, 0, 160), QColor(230, 120, 0), QColor(0, 140, 140), QColor(140, 90, 40), QColor(220, 0, 120), QColor(110, 130, 0) };
#define NCURVECOLORS ( (int)( sizeof(curveColors) / sizeof(curveColors[0]) ) )



AnimEditor::AnimEditor( QWidget *parent ) : QWidget( parent ),
	currentFilterWidget( NULL )
{
	setupUi( this );

	// the animatable parameters of the effect: choose the edited one, show the curves of the others
	paramList = new QListWidget( this );
	paramList->setMaximumWidth( 150 );
	paramList->setFocusPolicy( Qt::NoFocus );
	paramList->setToolTip( tr( "Parameter to edit. The checked parameters are shown in the graph and edited together:\nkeys created, moved horizontally, deleted or changed at the same time apply to all of them." ) );
	paramList->setVisible( false );
	horizontalLayout->insertWidget( 0, paramList );
	connect( paramList, SIGNAL(currentRowChanged(int)), this, SLOT(paramRowChanged(int)) );
	connect( paramList, SIGNAL(itemChanged(QListWidgetItem*)), this, SLOT(paramItemChanged(QListWidgetItem*)) );

	animItem = new AnimItem();
	connect( animItem, SIGNAL(updateFrame()), this, SIGNAL(updateFrame()) );
	connect( animItem, SIGNAL(ovdValueChanged(ParameterWidget*)), this, SIGNAL(ovdValueChanged(ParameterWidget*)) );
	connect( animItem, SIGNAL(seekTo(double)), this, SIGNAL(seekTo(double)) );
	connect( animItem, SIGNAL(animUndoCommand(QSharedPointer<Filter>,QList<AnimationChange>,bool)),
			 this, SIGNAL(animUndoCommand(QSharedPointer<Filter>,QList<AnimationChange>,bool)) );
	animScene = new AnimScene( animItem );

	graphicsView->setVerticalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
	graphicsView->setFocusPolicy( Qt::NoFocus );
	graphicsView->setAlignment( Qt::AlignLeft | Qt::AlignTop );
	graphicsView->setScene( animScene );

	connect( graphicsView, SIGNAL(sizeChanged(const QSize&)), animScene, SLOT(viewSizeChanged(const QSize&)) );
	connect( quitBtn, SIGNAL(clicked()), this, SLOT(editorQuit()) );
	connect( removeGraphBtn, SIGNAL(clicked()), this, SLOT(removeGraph()) );
}



void AnimEditor::setCursorPos( double pts, bool isPlaying )
{
	animItem->setCursorPos( pts, isPlaying );
}



void AnimEditor::clearParamList()
{
	paramList->blockSignals( true );
	paramList->clear();
	paramList->blockSignals( false );
	paramList->setVisible( false );
	listParams.clear();
	currentFilterWidget = NULL;
}



void AnimEditor::fillParamList( FilterWidget *f, Parameter *active )
{
	clearParamList();
	currentFilterWidget = f;
	listParams = f->animatableParams();

	paramList->blockSignals( true );
	for ( int i = 0; i < listParams.count(); ++i ) {
		Parameter *p = listParams[i];
		QString name = p->name.trimmed();
		if ( name.endsWith( ':' ) )
			name.chop( 1 );

		QPixmap swatch( 10, 10 );
		swatch.fill( curveColors[i % NCURVECOLORS] );
		QListWidgetItem *item = new QListWidgetItem( QIcon( swatch ), name, paramList );
		// the animated parameters are shown, and edited together with the one which is selected
		item->setFlags( item->flags() | Qt::ItemIsUserCheckable );
		item->setCheckState( p->graph.keys.count() ? Qt::Checked : Qt::Unchecked );
		if ( p == active )
			paramList->setCurrentRow( i );
	}
	paramList->blockSignals( false );
	paramList->setVisible( listParams.count() > 1 );
}



void AnimEditor::updateGhosts()
{
	QList<Parameter*> params;
	QList<QColor> colors;
	int active = paramList->currentRow();
	for ( int i = 0; i < listParams.count(); ++i ) {
		QListWidgetItem *item = paramList->item( i );
		if ( i != active && item && ( item->flags() & Qt::ItemIsUserCheckable ) && item->checkState() == Qt::Checked
				&& listParams[i]->graph.keys.count() ) {
			params.append( listParams[i] );
			colors.append( curveColors[i % NCURVECOLORS] );
		}
	}
	animItem->setGhosts( params, colors );
}



void AnimEditor::paramRowChanged( int row )
{
	if ( !currentFilterWidget || row < 0 || row >= listParams.count() )
		return;

	Parameter *p = listParams[row];
	ParameterWidget *pw = currentFilterWidget->getParamWidget( p );
	if ( !pw )
		return;

	// the edited parameter now has a curve to show
	animItem->setCurrentParam( currentFilterWidget, pw, p );
	paramList->blockSignals( true );
	paramList->item( row )->setCheckState( Qt::Checked );
	paramList->blockSignals( false );
	updateGhosts();
}



void AnimEditor::paramItemChanged( QListWidgetItem *item )
{
	int row = paramList->row( item );
	if ( row < 0 || row >= listParams.count() )
		return;

	if ( row == paramList->currentRow() ) {
		// the edited parameter is always shown
		paramList->blockSignals( true );
		item->setCheckState( Qt::Checked );
		paramList->blockSignals( false );
	}
	else if ( item->checkState() == Qt::Checked && !listParams[row]->graph.keys.count() ) {
		// a flat curve to start with, as when the editor is opened on a parameter
		Parameter *p = listParams[row];
		double val = p->getNormalizedKeyValue( p->value.toDouble() );
		p->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 0, val ) );
		p->graph.keys.append( AnimationKey( AnimationKey::LINEAR, 1, val ) );
		// the value of the parameter is now driven by its curve
		currentFilterWidget->setAnimActive( listParams[paramList->currentRow()] );
	}
	updateGhosts();
}



void AnimEditor::removeGraph()
{
	if ( QMessageBox::question( this, tr( "Remove animation" ), tr( "Do you want to remove this animation?" ),
		QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok ) == QMessageBox::Ok )
	{
		animItem->removeGraph();
		animItem->quitEditor();
		clearParamList();
		emit quitEditor();
	}
}



void AnimEditor::editorQuit()
{
	animItem->quitEditor();
	clearParamList();
	emit quitEditor();
}



void AnimEditor::setCurrentParam( FilterWidget *f, ParameterWidget *pw, Parameter *p )
{
	animItem->setCurrentParam( f, pw, p );

	if ( !f || !pw || !p ) {
		clearParamList();
		return;
	}
	fillParamList( f, p );
	updateGhosts();
}



void AnimEditor::setFrameDuration( double d )
{
	animItem->setFrameDuration( d );
}



bool AnimEditor::refreshParam( Parameter *p )
{
	return animItem->refresh( p );
}



void AnimEditor::ovdUpdate( QList<OVDUpdateMessage> msg )
{
	animItem->ovdUpdate( msg );
}


void AnimEditor::filterDeleted( Clip *c, QSharedPointer<Filter> f )
{
	if ( animItem->filterDeleted( c, f ) ) {
		clearParamList();
		emit quitEditor();
	}
}
