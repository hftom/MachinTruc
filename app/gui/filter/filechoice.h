#ifndef FILECHOICE_H
#define FILECHOICE_H

#include <QBoxLayout>
#include <QComboBox>
#include <QLabel>

#include "parameterwidget.h"



// A list of built-in choices, plus the possibility to pick a .cube file.
// The parameter value is the built-in identifier or the file path.
class FileChoice : public ParameterWidget
{
	Q_OBJECT
public:
	FileChoice( QWidget *parent, Parameter *p );
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

private slots:
	void activated( int index );
	void browse();

private:
	void showValue( const QString &value );

	QString current;
	int nbuiltins;
	QComboBox *combo;
	QLabel *error;
	QBoxLayout *box;
};

#endif // FILECHOICE_H
