#ifndef CHOICE_H
#define CHOICE_H

#include <QBoxLayout>
#include <QComboBox>

#include "parameterwidget.h"



// A list of choices, the value is the index.
class Choice : public ParameterWidget
{
	Q_OBJECT
public:
	Choice( QWidget *parent, Parameter *p );
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

private slots:
	void activated( int index );

private:
	QComboBox *combo;
	QBoxLayout *box;
};

#endif // CHOICE_H
