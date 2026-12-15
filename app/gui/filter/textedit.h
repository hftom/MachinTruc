#ifndef TEXTEDIT_H
#define TEXTEDIT_H

#include <QTextEdit>
#include <QFontComboBox>
#include <QToolButton>
#include <QSpinBox>
#include <QBoxLayout>
#include <QComboBox>
#include <QLabel>

#include "parameterwidget.h"



class TextEdit : public ParameterWidget
{
	Q_OBJECT
public:
	TextEdit( QWidget *parent, Parameter *p );
	QLayout *getLayout() { return box; }
	
	virtual void animValueChanged( double /*val*/ ) {};
	
private slots:
	void fontChanged( const QFont &font );
	void fontSizeChanged( int val );
	void showColorDialog();
	void showBackgroundColorDialog();
	void outlineSizeChanged( int val );
	void showOutlineColorDialog();
	void textChanged();
	
	void outlineColorChanged( const QColor& );
	void colorChanged( const QColor& );
	void backgroundColorChanged( const QColor& );

	void arrowChanged( int val );
	void updateEnabled();
	void showBorderColorDialog();
	void borderColorChanged( const QColor& );
	
	void hhBtnClicked();
	void mmBtnClicked();
	void ssBtnClicked();
	void iiBtnClicked();
	
private:
	QTextEdit *editor;
	QFontComboBox *fontCombo;
	QSpinBox *fontSizeSpin, *outlineSizeSpin;
	QToolButton *boldBtn, *italicBtn, *colorBtn, *backgroundColorBtn, *outlineColorBtn;
	QToolButton *alignLeftBtn, *alignCenterBtn, *alignRightBtn;
	QToolButton *hhBtn, *mmBtn, *ssBtn, *iiBtn;
	QComboBox *arrowTypeCombo;
	QSpinBox *arrowSizeSpin;
	FSlider *arrowPosSlider;
	// shape of the box, border, shadow, minimum size, target of the pointer
	QComboBox *shapeCombo;
	QSpinBox *radiusSpin, *borderSpin, *shadowSpin;
	QToolButton *borderColorBtn;
	QSpinBox *minWidthSpin, *minHeightSpin, *tipXSpin, *tipYSpin;
	QLabel *tipLabel;
	QBoxLayout *box;
	
	QColor fontColor, backgroundColor, outlineColor, borderColor;
};

#endif // TEXTEDIT_H