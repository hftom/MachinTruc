#ifndef VUMETER_H
#define VUMETER_H

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include "audioout/audiometer.h"



// Stereo peak bars in dBFS, made of small lit segments, with the momentary and
// short-term loudness in LUFS. A light above each bar stays on once the peaks have
// reached the limit of the limiter, until the meter is clicked.
class VuMeter : public QWidget
{
	Q_OBJECT
public:
	VuMeter( AudioMeter *m, QWidget *parent = 0 );

protected:
	void paintEvent( QPaintEvent* );
	void mousePressEvent( QMouseEvent* );

private slots:
	void refresh();

private:
	int toY( float db, const QRect &r ) const;
	static QColor colorAt( float db );
	QRect barArea() const;

	AudioMeter *meter;
	QTimer timer;
	QElapsedTimer clock, idle, limited;
	float level[2], hold[2];
	qint64 holdTime[2], lastTick;
	bool clipped[2];
	float momentary, shortTerm;
	quint32 serial;
};

#endif // VUMETER_H
