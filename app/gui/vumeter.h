#ifndef VUMETER_H
#define VUMETER_H

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include "audioout/audiometer.h"



// Stereo peak bars in dBFS, with the momentary and short-term loudness in LUFS.
class VuMeter : public QWidget
{
	Q_OBJECT
public:
	VuMeter( AudioMeter *m, QWidget *parent = 0 );

protected:
	void paintEvent( QPaintEvent* );

private slots:
	void refresh();

private:
	int toY( float db, const QRect &r ) const;

	AudioMeter *meter;
	QTimer timer;
	QElapsedTimer clock, idle, limited;
	float level[2], hold[2];
	qint64 holdTime[2];
	float momentary, shortTerm;
	quint32 serial;
};

#endif // VUMETER_H
