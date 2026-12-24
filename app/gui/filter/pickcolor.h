#ifndef PICKCOLOR_H
#define PICKCOLOR_H

#include <QBoxLayout>
#include <QPushButton>
#include <QSharedPointer>

#include "engine/filter.h"
#include "parameterwidget.h"



// A color chosen in a dialog or picked on the video.
class PickColor : public ParameterWidget
{
	Q_OBJECT
public:
	PickColor( QWidget *parent, Parameter *p, QSharedPointer<Filter> f );
	~PickColor();
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

signals:
	// the image must be rendered again
	void refreshRequest();

private slots:
	void showDialog();
	void pickToggled( bool on );
	void colorPicked( const QColor &col );
	void pickCancelled();
	void colorChanged( const QColor &col );

private:
	void showColor( const QColor &col );
	void setPicking( bool on );

	QSharedPointer<Filter> filter;
	bool picking, wasBypassed;
	QPushButton *colorBtn, *pickBtn;
	QBoxLayout *box;
};

#endif // PICKCOLOR_H
