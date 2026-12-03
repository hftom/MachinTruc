#ifndef LINETEXT_H
#define LINETEXT_H

#include <QBoxLayout>
#include <QFontComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>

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

// several lines of text
class TextBlock : public ParameterWidget
{
	Q_OBJECT
public:
	TextBlock( QWidget *parent, Parameter *p );
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

private slots:
	void textChanged();

private:
	QPlainTextEdit *edit;
	QBoxLayout *box;
};



// a subtitles file
class SrtFile : public ParameterWidget
{
	Q_OBJECT
public:
	SrtFile( QWidget *parent, Parameter *p );
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

private slots:
	void browse();

private:
	void showValue( const QString &path );

	QLabel *status;
	QBoxLayout *box;
};

#endif // LINETEXT_H
