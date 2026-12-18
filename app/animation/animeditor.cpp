#include <QMessageBox>
#include "gui/ask.h"
#include <QPixmap>
#include <QPainter>
#include <QIcon>
#include <QSignalMapper>
#include <QScrollBar>
#include <QShortcut>

#include "animeditor.h"



// colors of the curves of the parameters which aren't edited
static const QColor curveColors[] = { QColor(128, 0, 160), QColor(230, 120, 0), QColor(0, 140, 140), QColor(140, 90, 40), QColor(220, 0, 120), QColor(110, 130, 0) };
#define NCURVECOLORS ( (int)( sizeof(curveColors) / sizeof(curveColors[0]) ) )



// the buttons of the interpolations, in the order of the control grid
static const int typeButtonTypes[] = { AnimationKey::CONSTANT, AnimationKey::LINEAR, AnimationKey::EASEIN, AnimationKey::EASEOUT, AnimationKey::CURVE };



AnimEditor::AnimEditor( QWidget *parent ) : QWidget( parent ),
	shownType( -1 ),
	currentFilterWidget( NULL )
{
	setupUi( this );

	// the animatable parameters of the effect: choose the edited one, show the curves of the others
	paramList = new QListWidget( this );
	paramList->setMaximumWidth( 150 );
	paramList->setFocusPolicy( Qt::NoFocus );
	paramList->setToolTip( tr( "Parameter to edit. The checked parameters are shown and edited together." ) );
	paramList->setVisible( false );
	horizontalLayout->insertWidget( 0, paramList );
	connect( paramList, SIGNAL(currentRowChanged(int)), this, SLOT(paramRowChanged(int)) );
	connect( paramList, SIGNAL(itemChanged(QListWidgetItem*)), this, SLOT(paramItemChanged(QListWidgetItem*)) );

	animItem = new AnimItem();
	connect( animItem, SIGNAL(updateFrame()), this, SIGNAL(updateFrame()) );
	connect( animItem, SIGNAL(hovered(int)), this, SIGNAL(hovered(int)) );
	connect( animItem, SIGNAL(ovdValueChanged(ParameterWidget*)), this, SIGNAL(ovdValueChanged(ParameterWidget*)) );
	connect( animItem, SIGNAL(seekTo(double)), this, SIGNAL(seekTo(double)) );
	connect( animItem, SIGNAL(keyTypeChanged(int)), this, SLOT(keyTypeChanged(int)) );
	connect( animItem, SIGNAL(animUndoCommand(QSharedPointer<Filter>,QList<AnimationChange>,bool)),
			 this, SIGNAL(animUndoCommand(QSharedPointer<Filter>,QList<AnimationChange>,bool)) );
	animScene = new AnimScene( animItem );

	graphicsView->setVerticalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
	graphicsView->setFocusPolicy( Qt::NoFocus );
	graphicsView->setAlignment( Qt::AlignLeft | Qt::AlignTop );
	graphicsView->setScene( animScene );

	// zoomed in time: the item is wider than the view, which scrolls (without scroll bar: the item draws where the view is)
	graphicsView->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
	// the scroll bar is drawn in the item, it moves with the scene: no partial repaint after a scroll
	graphicsView->setViewportUpdateMode( QGraphicsView::FullViewportUpdate );
	connect( animItem, SIGNAL(viewChanged(double,double)), animScene, SLOT(viewChanged(double,double)) );
	connect( graphicsView->horizontalScrollBar(), SIGNAL(valueChanged(int)), this, SLOT(viewScrolled(int)) );
	connect( graphicsView, SIGNAL(sizeChanged(const QSize&)), animScene, SLOT(viewSizeChanged(const QSize&)) );
	connect( quitBtn, SIGNAL(clicked()), this, SLOT(editorQuit()) );

	// keyboard: only active while the editor is shown (the arrows alone step by frame, Alt+arrows go to the edges of the effect)
	new QShortcut( QKeySequence( "Ctrl+Left" ), this, SLOT(previousKey()) );
	new QShortcut( QKeySequence( "Ctrl+Right" ), this, SLOT(nextKey()) );
	new QShortcut( QKeySequence( Qt::Key_Delete ), this, SLOT(deleteKeyAtCursor()) );
	connect( removeGraphBtn, SIGNAL(clicked()), this, SLOT(removeGraph()) );
	setupTypeButtons();
}



// Icon of an interpolation: the curve from one key to the next, in the color of the type, and the shape of the key.
// Transparent background: it's drawn on the buttons of the dark panel, hence the lightened colors.
static QIcon typeIcon( int type, int S )
{
	QPixmap pm( S, S );
	pm.fill( Qt::transparent );
	QPainter p( &pm );
	p.setRenderHint( QPainter::Antialiasing );

	QColor color = KeyItem::typeColor( type ).lighter( 170 );
	QPen pen( color );
	pen.setWidthF( 1.6 );
	p.setPen( pen );
	QPointF last;
	const double m = S * 0.22;
	const double x0 = m, x1 = S - m, y0 = S - m, y1 = m;
	for ( int i = 0; i <= 24; ++i ) {
		double x = i / 24.0;
		QPointF pt( x0 + ( x1 - x0 ) * x, y0 + ( y1 - y0 ) * AnimationKey::interpolate( type, 0, 1, x ) );
		if ( i > 0 )
			p.drawLine( last, pt );
		last = pt;
	}

	// the shape of the key at the start of the curve
	p.setPen( QPen( QColor(230, 230, 230), 1 ) );
	p.setBrush( color );
	double r = S * 0.2;
	KeyItem::drawShape( &p, type, QRectF( x0 - r, y0 - r, 2 * r, 2 * r ) );
	return QIcon( pm );
}



void AnimEditor::setupTypeButtons()
{
	QToolButton *btns[] = { constantBtn, linearBtn, easeInBtn, easeOutBtn, easeInOutBtn };
	QString tips[] = { tr( "Constant" ), tr( "Linear" ), tr( "Ease in" ), tr( "Ease out" ), tr( "Ease in/out" ) };

	QSignalMapper *mapper = new QSignalMapper( this );
	for ( int i = 0; i < 5; ++i ) {
		typeButtons[i] = btns[i];
		// same size as the other buttons of the grid
		QSize size = btns[i]->sizeHint();
		btns[i]->setText( "" );
		btns[i]->setIcon( typeIcon( typeButtonTypes[i], 16 ) );
		btns[i]->setIconSize( QSize( 16, 16 ) );
		btns[i]->setFixedSize( size );
		btns[i]->setCheckable( true );
		btns[i]->setFocusPolicy( Qt::NoFocus );
		btns[i]->setToolTip( tr( "Interpolation of the key at the cursor: %1" ).arg( tips[i] ) );
		mapper->setMapping( btns[i], typeButtonTypes[i] );
		connect( btns[i], SIGNAL(clicked()), mapper, SLOT(map()) );
	}
	connect( mapper, SIGNAL(mappedInt(int)), this, SLOT(typeButtonClicked(int)) );
}



void AnimEditor::showKeyType( int type )
{
	shownType = type;
	for ( int i = 0; i < 5; ++i )
		typeButtons[i]->setChecked( typeButtonTypes[i] == type );
}



void AnimEditor::keyTypeChanged( int type )
{
	showKeyType( type );
}



void AnimEditor::typeButtonClicked( int type )
{
	animItem->setKeyTypeAtCursor( type );
	showKeyType( shownType ); // the button only shows the state of the key
}



void AnimEditor::viewScrolled( int value )
{
	animItem->setScrollX( value );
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
	if ( ask( this, tr( "Remove animation" ), tr( "Do you want to remove this animation?" ),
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


void AnimEditor::filtersDeleted( Clip *c, QList< QSharedPointer<Filter> > filters )
{
	foreach ( QSharedPointer<Filter> f, filters ) {
		if ( !animItem->filterDeleted( c, f ) )
			continue;
		clearParamList();
		emit quitEditor();
	}
}
