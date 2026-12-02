#ifndef ANALYSISSTATUS_H
#define ANALYSISSTATUS_H

#include <QBoxLayout>
#include <QLabel>
#include <QTimer>

#include "engine/clip.h"
#include "parameterwidget.h"



// Requests the analysis of the file of the clip if it is not in the cache yet,
// and displays what has been measured on the part used.
class AnalysisStatus : public ParameterWidget
{
	Q_OBJECT
public:
	AnalysisStatus( QWidget *parent, Parameter *p, Clip *c );
	QLayout *getLayout() { return box; }

	virtual void animValueChanged( double /*val*/ ) {};

private slots:
	void refresh();

private:
	QString path;
	double start, duration;
	QTimer timer;
	QLabel *text;
	QBoxLayout *box;
};

#endif // ANALYSISSTATUS_H
