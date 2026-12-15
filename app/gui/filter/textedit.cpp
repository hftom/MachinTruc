#include <QDebug>
#include <QLabel>
#include <QColorDialog>

#include "textedit.h"



TextEdit::TextEdit( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	fontColor.setRgb( 0, 0, 0 );
	backgroundColor.setRgb( 0, 0, 0, 0 );
	outlineColor.setRgb( 0, 0, 0 );
	borderColor.setRgb( 0, 0, 0 );

	box = new QBoxLayout( QBoxLayout::TopToBottom );
	box->setContentsMargins( 0, 0, 0, 0 );
	
	QBoxLayout *fontLayout = new QBoxLayout( QBoxLayout::LeftToRight );
	fontCombo = new QFontComboBox();
	widgets.append( fontCombo );
	fontLayout->addWidget( fontCombo );
	
	fontSizeSpin = new QSpinBox();
	widgets.append( fontSizeSpin );
	fontSizeSpin->setRange( 1, 999 );
	fontSizeSpin->setValue( 10 );
	fontLayout->addWidget( fontSizeSpin );
	
	boldBtn = new QToolButton();
	widgets.append( boldBtn );
	boldBtn->setIcon( QIcon(":/toolbar/icons/format-text-bold.png") );
	boldBtn->setCheckable( true );
	fontLayout->addWidget( boldBtn );
	
	italicBtn = new QToolButton();
	widgets.append( italicBtn );
	italicBtn->setIcon( QIcon(":/toolbar/icons/format-text-italic.png") );
	italicBtn->setCheckable( true );
	fontLayout->addWidget( italicBtn );
	
	colorBtn = new QToolButton();
	widgets.append( colorBtn );
	colorBtn->setIcon( QIcon(":/toolbar/icons/format-text-color.png") );
	fontLayout->addWidget( colorBtn );
	
	backgroundColorBtn = new QToolButton();
	widgets.append( backgroundColorBtn );
	backgroundColorBtn->setIcon( QIcon(":/toolbar/icons/fill-color.png") );
	fontLayout->addWidget( backgroundColorBtn );
	
	fontLayout->insertStretch( -1, 1 );
	box->addLayout( fontLayout );
	
	QBoxLayout *outlineLayout = new QBoxLayout( QBoxLayout::LeftToRight );
	alignLeftBtn = new QToolButton();
	widgets.append( alignLeftBtn );
	alignLeftBtn->setIcon( QIcon(":/toolbar/icons/format-justify-left.png") );
	alignLeftBtn->setCheckable( true );
	alignLeftBtn->setAutoExclusive( true );
	outlineLayout->addWidget( alignLeftBtn );
	
	alignCenterBtn = new QToolButton();
	widgets.append( alignCenterBtn );
	alignCenterBtn->setIcon( QIcon(":/toolbar/icons/format-justify-center.png") );
	alignCenterBtn->setCheckable( true );
	alignCenterBtn->setAutoExclusive( true );
	outlineLayout->addWidget( alignCenterBtn );
	
	alignRightBtn = new QToolButton();
	widgets.append( alignRightBtn );
	alignRightBtn->setIcon( QIcon(":/toolbar/icons/format-justify-right.png") );
	alignRightBtn->setCheckable( true );
	alignRightBtn->setAutoExclusive( true );
	outlineLayout->addWidget( alignRightBtn );
	
	QLabel *lab = new QLabel( tr("Outline") );
	widgets.append( lab );
	outlineLayout->addWidget( lab );
	
	outlineSizeSpin = new QSpinBox();
	widgets.append( outlineSizeSpin );
	outlineSizeSpin->setRange( 0, 999 );
	outlineLayout->addWidget( outlineSizeSpin );
	
	outlineColorBtn = new QToolButton();
	widgets.append( outlineColorBtn );
	outlineColorBtn->setIcon( QIcon(":/toolbar/icons/format-text-color.png") );
	outlineLayout->addWidget( outlineColorBtn );
	
	outlineLayout->addSpacerItem( new QSpacerItem(20,0) );
	
	hhBtn = new QToolButton();
	hhBtn->setText("hh");
	widgets.append( hhBtn );
	outlineLayout->addWidget( hhBtn );
	
	mmBtn = new QToolButton();
	mmBtn->setText("mm");
	widgets.append( mmBtn );
	outlineLayout->addWidget( mmBtn );
	
	ssBtn = new QToolButton();
	ssBtn->setText("ss");
	widgets.append( ssBtn );
	outlineLayout->addWidget( ssBtn );
	
	iiBtn = new QToolButton();
	iiBtn->setText("ii");
	widgets.append( iiBtn );
	outlineLayout->addWidget( iiBtn );
	
	outlineLayout->insertStretch( -1, 1 );
	box->addLayout( outlineLayout );
	
	editor = new QTextEdit();
	widgets.append( editor );
	box->addWidget( editor );
	
	QBoxLayout *arrowLayout = new QBoxLayout( QBoxLayout::LeftToRight );
	QLabel *arrowLabel = new QLabel(tr("Arrow:"));
	widgets.append( arrowLabel );
	arrowLayout->addWidget( arrowLabel );
	
	arrowTypeCombo = new QComboBox();
	widgets.append( arrowTypeCombo );
	arrowTypeCombo->addItem( tr("None") );
	arrowTypeCombo->addItem( tr("Left") );
	arrowTypeCombo->addItem( tr("Right") );
	arrowTypeCombo->addItem( tr("Top") );
	arrowTypeCombo->addItem( tr("Bottom") );
	arrowTypeCombo->addItem( tr("Pointer") );
	arrowLayout->addWidget( arrowTypeCombo );
	
	arrowSizeSpin = new QSpinBox();
	widgets.append( arrowSizeSpin );
	arrowSizeSpin->setRange( 1, 100 );
	arrowSizeSpin->setValue(50);
	arrowLayout->addWidget( arrowSizeSpin );
	
	arrowPosSlider = new FSlider(NULL);
	widgets.append( arrowPosSlider );
	arrowPosSlider->setRange(0, 100);
	arrowPosSlider->setValue(50);
	arrowLayout->addWidget( arrowPosSlider );
	
	box->addLayout( arrowLayout );

	// the box: its shape, its border, its shadow
	QBoxLayout *shapeLayout = new QBoxLayout( QBoxLayout::LeftToRight );
	QLabel *shapeLabel = new QLabel( tr("Box:") );
	widgets.append( shapeLabel );
	shapeLayout->addWidget( shapeLabel );

	shapeCombo = new QComboBox();
	widgets.append( shapeCombo );
	shapeCombo->addItem( tr("Rectangle") );
	shapeCombo->addItem( tr("Rounded") );
	shapeCombo->addItem( tr("Ellipse") );
	shapeLayout->addWidget( shapeCombo );

	radiusSpin = new QSpinBox();
	widgets.append( radiusSpin );
	radiusSpin->setRange( 0, 50 );
	radiusSpin->setValue( 25 );
	radiusSpin->setSuffix( " %" );
	radiusSpin->setToolTip( tr("Roundness of the corners") );
	shapeLayout->addWidget( radiusSpin );

	QLabel *borderLabel = new QLabel( tr("Border") );
	widgets.append( borderLabel );
	shapeLayout->addWidget( borderLabel );

	borderSpin = new QSpinBox();
	widgets.append( borderSpin );
	borderSpin->setRange( 0, 99 );
	shapeLayout->addWidget( borderSpin );

	borderColorBtn = new QToolButton();
	widgets.append( borderColorBtn );
	borderColorBtn->setIcon( QIcon(":/toolbar/icons/format-text-color.png") );
	shapeLayout->addWidget( borderColorBtn );

	QLabel *shadowLabel = new QLabel( tr("Shadow") );
	widgets.append( shadowLabel );
	shapeLayout->addWidget( shadowLabel );

	shadowSpin = new QSpinBox();
	widgets.append( shadowSpin );
	shadowSpin->setRange( 0, 50 );
	shapeLayout->addWidget( shadowSpin );

	shapeLayout->insertStretch( -1, 1 );
	box->addLayout( shapeLayout );

	// the size of the box, and where the pointer points
	QBoxLayout *sizeLayout = new QBoxLayout( QBoxLayout::LeftToRight );
	QLabel *minLabel = new QLabel( tr("Minimum size:") );
	widgets.append( minLabel );
	sizeLayout->addWidget( minLabel );

	minWidthSpin = new QSpinBox();
	widgets.append( minWidthSpin );
	minWidthSpin->setRange( 0, 100 );
	minWidthSpin->setSuffix( tr(" % wide") );
	minWidthSpin->setToolTip( tr("Minimum width, in percent of the picture (0: the text)") );
	sizeLayout->addWidget( minWidthSpin );

	minHeightSpin = new QSpinBox();
	widgets.append( minHeightSpin );
	minHeightSpin->setRange( 0, 100 );
	minHeightSpin->setSuffix( tr(" % high") );
	minHeightSpin->setToolTip( tr("Minimum height, in percent of the picture (0: the text). With no text, a frame.") );
	sizeLayout->addWidget( minHeightSpin );

	tipLabel = new QLabel( tr("Points to") );
	widgets.append( tipLabel );
	sizeLayout->addWidget( tipLabel );

	tipXSpin = new QSpinBox();
	widgets.append( tipXSpin );
	tipXSpin->setRange( -100, 100 );
	tipXSpin->setValue( 30 );
	tipXSpin->setPrefix( "x " );
	tipXSpin->setSuffix( " %" );
	tipXSpin->setToolTip( tr("Horizontal distance from the center of the box to the tip of the pointer, in percent of the width of the picture") );
	sizeLayout->addWidget( tipXSpin );

	tipYSpin = new QSpinBox();
	widgets.append( tipYSpin );
	tipYSpin->setRange( -100, 100 );
	tipYSpin->setValue( 30 );
	tipYSpin->setPrefix( "y " );
	tipYSpin->setSuffix( " %" );
	tipYSpin->setToolTip( tr("Vertical distance from the center of the box to the tip of the pointer, in percent of the height of the picture") );
	sizeLayout->addWidget( tipYSpin );

	sizeLayout->insertStretch( -1, 1 );
	box->addLayout( sizeLayout );
	
	QStringList sl = p->value.toString().split("\n");
	if ( sl.count() ) {
		QStringList desc = sl[0].split("|");
		if ( desc.count() >= 9 ) {
			QFont f;
			f.fromString( desc[0] );
			f.setPointSize( desc[1].toInt() );
			fontSizeSpin->setValue( desc[1].toInt() );
			f.setBold( desc[2].toInt() );
			boldBtn->setChecked( desc[2].toInt() );
			f.setItalic( desc[3].toInt() );
			italicBtn->setChecked( desc[3].toInt() );
			fontCombo->setCurrentFont( f );
			
			QStringList fc = desc[4].split( "." );
			if ( fc.count() == 2 ) {
				fontColor.setNamedColor( fc[ 0 ] );
				fontColor.setAlpha( fc[ 1 ].toInt() );
			}
			
			QStringList bc = desc[5].split( "." );
			if ( bc.count() == 2 ) {
				backgroundColor.setNamedColor( bc[ 0 ] );
				backgroundColor.setAlpha( bc[ 1 ].toInt() );
			}

			alignLeftBtn->setChecked( false );
			switch ( desc[6].toInt() ) {
				case 1: alignLeftBtn->setChecked( true ); break;
				case 2: alignCenterBtn->setChecked( true ); break;
				case 3: alignRightBtn->setChecked( true ); break;
			}					
			
			outlineSizeSpin->setValue( desc[7].toInt() );
			
			QStringList oc = desc[8].split( "." );
			if ( oc.count() == 2 ) {
				outlineColor.setNamedColor( oc[ 0 ] );
				outlineColor.setAlpha( oc[ 1 ].toInt() );
			}
			
			sl.takeFirst();
			editor->setPlainText( sl.join("\n") );
		}
		if ( desc.count() >= 12 ) {
			arrowTypeCombo->setCurrentIndex(desc[9].toInt());
			arrowSizeSpin->setValue( desc[10].toInt() );
			arrowPosSlider->setValue( desc[11].toInt() );
		}
		if ( desc.count() >= 21 ) {
			shapeCombo->setCurrentIndex( qBound( 0, desc[12].toInt(), 2 ) );
			radiusSpin->setValue( desc[13].toInt() );
			borderSpin->setValue( desc[14].toInt() );
			QStringList kc = desc[15].split( "." );
			if ( kc.count() == 2 ) {
				borderColor.setNamedColor( kc[ 0 ] );
				borderColor.setAlpha( kc[ 1 ].toInt() );
			}
			minWidthSpin->setValue( desc[16].toInt() );
			minHeightSpin->setValue( desc[17].toInt() );
			tipXSpin->setValue( desc[18].toInt() );
			tipYSpin->setValue( desc[19].toInt() );
			shadowSpin->setValue( desc[20].toInt() );
		}
	}
	updateEnabled();
	
	connect( hhBtn, SIGNAL(clicked()), this, SLOT(hhBtnClicked()) );
	connect( mmBtn, SIGNAL(clicked()), this, SLOT(mmBtnClicked()) );
	connect( ssBtn, SIGNAL(clicked()), this, SLOT(ssBtnClicked()) );
	connect( iiBtn, SIGNAL(clicked()), this, SLOT(iiBtnClicked()) );

	connect( fontCombo, SIGNAL(currentFontChanged(const QFont&)), this, SLOT(fontChanged(const QFont&)) );
	connect( fontSizeSpin, SIGNAL(valueChanged(int)), this, SLOT(fontSizeChanged(int)) );
	connect( boldBtn, SIGNAL(clicked()), this, SLOT(textChanged()) );
	connect( italicBtn, SIGNAL(clicked()), this, SLOT(textChanged()) );
	connect( alignLeftBtn, SIGNAL(clicked()), this, SLOT(textChanged()) );
	connect( alignRightBtn, SIGNAL(clicked()), this, SLOT(textChanged()) );
	connect( alignCenterBtn, SIGNAL(clicked()), this, SLOT(textChanged()) );
	connect( colorBtn, SIGNAL(clicked()), this, SLOT(showColorDialog()) );
	connect( backgroundColorBtn, SIGNAL(clicked()), this, SLOT(showBackgroundColorDialog()) );
	connect( outlineSizeSpin, SIGNAL(valueChanged(int)), this, SLOT(outlineSizeChanged(int)) );
	connect( outlineColorBtn, SIGNAL(clicked()), this, SLOT(showOutlineColorDialog()) );
	connect( editor, SIGNAL(textChanged()), this, SLOT(textChanged()) );
	
	connect( arrowTypeCombo, SIGNAL(activated(int)), this, SLOT(arrowChanged(int)) );
	connect( arrowSizeSpin, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );
	connect( arrowPosSlider, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );

	connect( shapeCombo, SIGNAL(activated(int)), this, SLOT(arrowChanged(int)) );
	connect( radiusSpin, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );
	connect( borderSpin, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );
	connect( borderColorBtn, SIGNAL(clicked()), this, SLOT(showBorderColorDialog()) );
	connect( shadowSpin, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );
	connect( minWidthSpin, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );
	connect( minHeightSpin, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );
	connect( tipXSpin, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );
	connect( tipYSpin, SIGNAL(valueChanged(int)), this, SLOT(arrowChanged(int)) );
}



// what does not apply to the chosen shape or arrow is greyed
void TextEdit::updateEnabled()
{
	radiusSpin->setEnabled( shapeCombo->currentIndex() == 1 );
	bool pointer = arrowTypeCombo->currentIndex() == 5;
	tipLabel->setEnabled( pointer );
	tipXSpin->setEnabled( pointer );
	tipYSpin->setEnabled( pointer );
	// the position of the other arrows is a place along a side
	arrowPosSlider->setEnabled( !pointer );
}



void TextEdit::showBorderColorDialog()
{
	QColorDialog dlg;
	dlg.setOption( QColorDialog::ShowAlphaChannel );
	dlg.setOption( QColorDialog::NoButtons );
	dlg.setCurrentColor( borderColor );
	connect( &dlg, SIGNAL(currentColorChanged(const QColor&)), this, SLOT(borderColorChanged(const QColor&)) );
	dlg.exec();
}



void TextEdit::borderColorChanged( const QColor &col )
{
	borderColor = col;
	textChanged();
}



void TextEdit::arrowChanged( int val )
{
	Q_UNUSED(val);
	updateEnabled();
	textChanged();
}



void TextEdit::hhBtnClicked()
{
	editor->insertPlainText("##hh##");
}



void TextEdit::mmBtnClicked()
{
	editor->insertPlainText("##mm##");
}



void TextEdit::ssBtnClicked()
{
	editor->insertPlainText("##ss##");
}



void TextEdit::iiBtnClicked()
{
	editor->insertPlainText("##ii##");
}



void TextEdit::showColorDialog()
{
	QColorDialog dlg;
	dlg.setOption( QColorDialog::ShowAlphaChannel );
	dlg.setOption( QColorDialog::NoButtons );
	dlg.setCurrentColor( fontColor );
	connect( &dlg, SIGNAL(currentColorChanged(const QColor&)), this, SLOT(colorChanged(const QColor&)) );
	dlg.exec();
}



void TextEdit::colorChanged( const QColor &col )
{
	fontColor = col;
	textChanged();
}



void TextEdit::showBackgroundColorDialog()
{
	QColorDialog dlg;
	dlg.setOption( QColorDialog::ShowAlphaChannel );
	dlg.setOption( QColorDialog::NoButtons );
	dlg.setCurrentColor( backgroundColor );
	connect( &dlg, SIGNAL(currentColorChanged(const QColor&)), this, SLOT(backgroundColorChanged(const QColor&)) );
	dlg.exec();
}



void TextEdit::backgroundColorChanged( const QColor &col )
{
	backgroundColor = col;
	textChanged();
}



void TextEdit::showOutlineColorDialog()
{
	QColorDialog dlg;
	dlg.setOption( QColorDialog::ShowAlphaChannel );
	dlg.setOption( QColorDialog::NoButtons );
	dlg.setCurrentColor( outlineColor );
	connect( &dlg, SIGNAL(currentColorChanged(const QColor&)), this, SLOT(outlineColorChanged(const QColor&)) );
	dlg.exec();;
}



void TextEdit::outlineColorChanged( const QColor &col )
{
	outlineColor = col;
	textChanged();
}



void TextEdit::fontSizeChanged( int )
{
	textChanged();
}



void TextEdit::outlineSizeChanged( int )
{
	textChanged();
}



void TextEdit::fontChanged( const QFont& )
{
	textChanged();
}



void TextEdit::textChanged()
{
	int align = 1;
	if ( alignCenterBtn->isChecked() )
		align = 2;
	else if ( alignRightBtn->isChecked() )
		align = 3;

	QString s = QString( "%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12|%13|%14|%15|%16|%17|%18|%19|%20|%21\n" ).arg( fontCombo->currentFont().toString() )
												.arg( fontSizeSpin->value() )
												.arg( boldBtn->isChecked() )
												.arg( italicBtn->isChecked() )
												.arg( fontColor.name() + "." + QString::number( fontColor.alpha() ) )
												.arg( backgroundColor.name() + "." + QString::number( backgroundColor.alpha() ) )
												.arg( align )
												.arg( outlineSizeSpin->value() )
												.arg( outlineColor.name() + "." + QString::number( outlineColor.alpha() ) )
												.arg( arrowTypeCombo->currentIndex() )
												.arg( arrowSizeSpin->value() )
												.arg( arrowPosSlider->value() )
												.arg( shapeCombo->currentIndex() )
												.arg( radiusSpin->value() )
												.arg( borderSpin->value() )
												.arg( borderColor.name() + "." + QString::number( borderColor.alpha() ) )
												.arg( minWidthSpin->value() )
												.arg( minHeightSpin->value() )
												.arg( tipXSpin->value() )
												.arg( tipYSpin->value() )
												.arg( shadowSpin->value() );
	s += editor->toPlainText();
	emit valueChanged( param, QVariant( s ) );
}
