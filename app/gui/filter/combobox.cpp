#include <QLabel>

#include "combobox.h"



ComboBox::ComboBox( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	box = new QBoxLayout( QBoxLayout::LeftToRight );
	box->setContentsMargins( 0, 0, 0, 0 );
	combo = new QComboBox();
	combo->addItem(tr("None"));
	widgets.append( combo );
	box->addWidget(new QLabel(p->name));
	box->addWidget( combo );

	connect( combo, SIGNAL(currentIndexChanged(int)), this, SLOT(stateChanged(int)) );
}



void ComboBox::addItem(QString item, QWidget *widget)
{
	addItem(item, QList<QWidget*>() << widget);
}



void ComboBox::addItem(QString item, const QList<QWidget*> &widgets)
{
	combo->addItem(item);
	itemList.append(widgets);
}



void ComboBox::initialize()
{
	combo->setCurrentIndex(param->value.toInt());
	showItem();
}



void ComboBox::showItem()
{
	int v = combo->currentIndex() - 1;
	// a group can belong to several items: hide everything first
	for (int i = 0; i < itemList.count(); ++i) {
		foreach (QWidget *w, itemList.at(i))
			w->hide();
	}
	if (v >= 0 && v < itemList.count()) {
		foreach (QWidget *w, itemList.at(v))
			w->show();
	}
}



void ComboBox::stateChanged( int val )
{
	showItem();

	emit valueChanged( param, QVariant(val) );
}