#ifndef LINETEXT_H
#define LINETEXT_H

#include <QBoxLayout>
#include <QFontComboBox>
#include <QLineEdit>

#include "parameterwidget.h"



// a single line of text
class LineText : public ParameterWidget
{
	Q_OBJECT
public:
	LineText( QWidget *parent, Parameter *p );
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

private slots:
	void textEdited( const QString &text );

private:
	QBoxLayout *box;
};



// a font family
class FontChoice : public ParameterWidget
{
	Q_OBJECT
public:
	FontChoice( QWidget *parent, Parameter *p );
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

private slots:
	void fontChanged( const QFont &font );

private:
	QBoxLayout *box;
};

#endif // LINETEXT_H
