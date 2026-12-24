#include "vfx/glcustom.h"

#include "filterwidget.h"

#include "inputdouble.h"
#include "sliderdouble.h"
#include "sliderint.h"
#include "colorchooser.h"
#include "checkbox.h"
#include "colorwheel.h"
#include "textedit.h"
#include "statustext.h"
#include "combobox.h"
#include "filechoice.h"
#include "curveeditor.h"
#include "pickcolor.h"
#include "choice.h"
#include "linetext.h"
#include "analysisstatus.h"



FilterWidget::FilterWidget( QWidget *parent, Clip *c, QSharedPointer<Filter> f ) : QWidget( parent ),
	clip( c ),
	filter( f )
{	
	QList<Parameter*> parameters = filter->getParameters();
	
	QVBoxLayout *vBoxLayout = new QVBoxLayout(this);
	QGridLayout* grid = new QGridLayout();
	QGroupBox *groupBox = NULL;
	ComboBox *combo = NULL;
	QMap<QString, QWidget*> groups;
	grid->setContentsMargins( 0, 0, 0, 0 );
	int row = 0;
	
	int i;
	for ( i = 0; i < parameters.count(); ++i ) {
		Parameter *p = parameters[i];
		if ( p->hidden )
			continue;
		ParameterWidget *pw = NULL;
		switch ( p->type ) {
			case Parameter::PGROUPCOMBO: {
				if (combo) {
					combo->initialize();
				}
				pw = combo = new ComboBox(this, p);
				break;
			}
			case Parameter::PGROUPITEM: {
				// the default value of a combined item names the groups it shows
				if (p->defValue.type() == QVariant::StringList) {
					QList<QWidget*> list;
					foreach (QString id, p->defValue.toStringList()) {
						if (groups.contains(id))
							list << groups.value(id);
					}
					if (combo) {
						combo->addItem(p->name, list);
					}
					break;
				}
				if (groupBox) {
					groupBox->setLayout(grid);
					vBoxLayout->addWidget(groupBox);
				}
				else {
					vBoxLayout->addLayout(grid);
				}
				groupBox = new QGroupBox(this);
				groups.insert(p->id, groupBox);
				if (combo) {
					combo->addItem(p->name, groupBox);
				}
				grid = new QGridLayout();
				break;
			}
			case Parameter::PDOUBLE: {
				pw = new SliderDouble( this, p, clip != 0 );
				break;
			}
			case Parameter::PINT: {
				pw = new SliderInt( this, p, clip != 0 );
				break;
			}
			case Parameter::PBOOL: {
				pw = new CheckBox( this, p );
				break;
			}
			case Parameter::PRGBCOLOR: {
				// the color can be taken on the video, which shows the picture without this effect
				pw = new PickColor( this, p, filter );
				connect( pw, SIGNAL(refreshRequest()), this, SIGNAL(updateFrame()) );
				break;
			}
			case Parameter::PRGBACOLOR: {
				pw = new ColorChooser( true, this, p, clip != 0 );
				break;
			}
			case Parameter::PCOLORWHEEL: {
				pw = new ColorWheel( this, p, clip != 0 );
				break;
			}
			case Parameter::PANALYSIS: {
				pw = new AnalysisStatus( this, p, clip );
				break;
			}
			case Parameter::PTEXTBLOCK: {
				pw = new TextBlock( this, p );
				break;
			}
			case Parameter::PSRTFILE: {
				pw = new SrtFile( this, p );
				break;
			}
			case Parameter::PLINETEXT: {
				pw = new LineText( this, p );
				break;
			}
			case Parameter::PFONT: {
				pw = new FontChoice( this, p );
				break;
			}
			case Parameter::PCHOICE: {
				pw = new Choice( this, p );
				break;
			}
			case Parameter::PPICKCOLOR: {
				pw = new PickColor( this, p, filter );
				connect( pw, SIGNAL(refreshRequest()), this, SIGNAL(updateFrame()) );
				break;
			}
			case Parameter::PCURVES: {
				pw = new CurveEditor( this, p );
				break;
			}
			case Parameter::PFILECHOICE: {
				pw = new FileChoice( this, p );
				break;
			}
			case Parameter::PSTRING: {
				pw = new TextEdit( this, p );
				break;
			}
			case Parameter::PINPUTDOUBLE: {
				pw = new InputDouble( this, p, clip != 0 );
				break;
			}
			case Parameter::PSHADEREDIT: {
				pw = new ShaderEdit( this, p );
				connect( pw, SIGNAL(compileShaderRequest(ThumbRequest)), this, SIGNAL(compileShaderRequest(ThumbRequest)) );
				break;
			}
			case Parameter::PSTATUS: {
				pw = new StatusText( this, p );
				connect( filter.data(), SIGNAL(statusUpdate(QString)), pw, SLOT(statusUpdate(QString)) );
				break;
			}
		}
		if ( pw ) {
			paramWidgets.append( pw );
			connect( pw, SIGNAL(valueChanged(Parameter*,QVariant)), this, SLOT(valueChanged(Parameter*,QVariant)) );
			connect( pw, SIGNAL(showAnimation(ParameterWidget*,Parameter*)), this, SLOT(showAnimation(ParameterWidget*,Parameter*)) );
			if ( p->layout.row != -1 )
				grid->addLayout( pw->getLayout(), p->layout.row, p->layout.column, p->layout.rowSpan, p->layout.columnSpan );
			else 
				grid->addLayout( pw->getLayout(), row++, 0 );
		}
		++row;
	}
	
	if (combo) {
		combo->initialize();
	}
	if (groupBox) {
		groupBox->setLayout(grid);
		vBoxLayout->addWidget(groupBox);
	}
	else {
		vBoxLayout->addLayout(grid);
	}
	// the height varies with what is shown: keep everything packed at the top
	if (combo) {
		foreach (QWidget *w, groups)
			w->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
		vBoxLayout->addStretch(1);
	}
	
	updateVisibility();

	// the crop changes the picture while edited: only when on screen
	if ( filter->getIdentifier() != "GLCrop" )
		filter->enableOVD( true );
}



void FilterWidget::showEvent( QShowEvent *event )
{
	QWidget::showEvent( event );
	if ( filter->getIdentifier() == "GLCrop" ) {
		filter->enableOVD( true );
		emit updateFrame();
	}
}



void FilterWidget::hideEvent( QHideEvent *event )
{
	QWidget::hideEvent( event );
	if ( filter->getIdentifier() == "GLCrop" ) {
		filter->enableOVD( false );
		emit updateFrame();
	}
}



static void setLayoutVisible( QLayout *layout, bool visible )
{
	for ( int i = 0; i < layout->count(); ++i ) {
		QLayoutItem *item = layout->itemAt( i );
		if ( item->widget() )
			item->widget()->setVisible( visible );
		else if ( item->layout() )
			setLayoutVisible( item->layout(), visible );
	}
}



void FilterWidget::updateVisibility()
{
	QList<Parameter*> parameters = filter->getParameters();
	for ( int i = 0; i < paramWidgets.count(); ++i ) {
		Parameter *p = paramWidgets[i]->getParameter();
		if ( p->dependsOn.isEmpty() )
			continue;
		for ( int j = 0; j < parameters.count(); ++j ) {
			if ( parameters[j]->id == p->dependsOn ) {
				setLayoutVisible( paramWidgets[i]->getLayout(), p->shownFor.contains( parameters[j]->value.toInt() ) );
				break;
			}
		}
	}
}



void FilterWidget::ovdValueChanged( ParameterWidget *exclude )
{
	for ( int i = 0; i < paramWidgets.count(); ++i ) {
		if ( paramWidgets[i] != exclude )
			paramWidgets[i]->ovdValueChanged();
	}
}



FilterWidget::~FilterWidget()
{
	filter->enableOVD( false );
}



void FilterWidget::setAnimActive( Parameter *p )
{
	int i;
	for ( i = 0; i < paramWidgets.count(); ++i ) {
		ParameterWidget *pw = paramWidgets[i];
		if ( pw->getParameter() == p ) {
			pw->setAnimActive( true );
		}
		else {
			pw->setAnimActive( false );
		}
	}
}



QList<Parameter*> FilterWidget::animatableParams()
{
	QList<Parameter*> list;
	for ( int i = 0; i < paramWidgets.count(); ++i ) {
		Parameter *p = paramWidgets[i]->getParameter();
		if ( p->keyframeable && !p->hidden
				&& ( p->type == Parameter::PDOUBLE || p->type == Parameter::PINT || p->type == Parameter::PINPUTDOUBLE ) )
			list.append( p );
	}
	return list;
}



ParameterWidget* FilterWidget::getParamWidget( Parameter *p )
{
	for ( int i = 0; i < paramWidgets.count(); ++i ) {
		if ( paramWidgets[i]->getParameter() == p )
			return paramWidgets[i];
	}
	return NULL;
}



void FilterWidget::deleteFilter()
{
	if ( clip )
		emit filterDeleted( clip, filter );
	else
		emit filterSourceDeleted();
}



void FilterWidget::moveUp()
{
	if ( clip )
		emit filterMoveUp( clip, filter );
}



void FilterWidget::moveDown()
{
	if ( clip )
		emit filterMoveDown( clip, filter );
}



void FilterWidget::valueChanged( Parameter *p, QVariant val )
{
	QVariant old = p->value;
	switch ( p->type ) {
		case Parameter::PDOUBLE:
		case Parameter::PINPUTDOUBLE: {
			p->value = qRound( val.toDouble() ) / 100.0;
			break;
		}
		default: {
			p->value = val;
			break;
		}
	}

	updateVisibility();

	emit paramUndoCommand(filter, p, old, p->value);
	
	if ( p->type == Parameter::PSHADEREDIT ) {
		GLCustom *f = (GLCustom*) filter.data();
		f->setCustomParams( val.toString() );
		emit reloadCurrentFilter();
	}
	else {
		emit updateFrame();
	}
}
