#ifndef SCOPES_H
#define SCOPES_H

#include <QCheckBox>
#include <QElapsedTimer>
#include <QToolButton>
#include <QMenu>
#include <QImage>
#include <QTimer>
#include <QWidget>

class AudioMeter;
class VideoWidget;



// Draws one scope from a (small) image of the composed frame.
class ScopeView : public QWidget
{
	Q_OBJECT
public:
	enum Type{ HISTOGRAM, WAVEFORM, PARADE, VECTORSCOPE };

	ScopeView( QWidget *parent = 0 );

	void setImage( const QImage &img );
	void setType( int t );
	// the name of the scope, written in a corner
	void setCaption( const QString &text ) { caption = text; update(); }

	// Rec.709 chroma, in [-0.5, 0.5]
	static QPointF chroma( int r, int g, int b );

protected:
	void paintEvent( QPaintEvent* );

private:
	void analyze();
	void histogram();
	void waveform( bool parade );
	void vectorscope();
	QRect plotArea() const;

	int type;
	QString caption;
	QImage source;
	// the analyzed data
	QImage plot;
	QVector<int> bins[4];
	double clippedLow, clippedHigh;
};



// The spectrum of the audio being played, from 20 Hz to 20 kHz on a logarithmic
// scale, in dBFS: a sine at full scale reads 0 dB. It rises at once and falls
// slowly, to be read.
class SpectrumView : public QWidget
{
	Q_OBJECT
public:
	// samples per analysis: 11.7 Hz between two values at 48 kHz
	enum { SIZE = 4096 };

	SpectrumView( AudioMeter *m, QWidget *parent = 0 );

	// The levels in dBFS of the frequencies from 0 to half the rate, SIZE / 2 of them,
	// of SIZE samples (Hann window).
	static QVector<float> spectrum( const float *samples );

	void setCaption( const QString &text ) { caption = text; update(); }

protected:
	void paintEvent( QPaintEvent* );
	void showEvent( QShowEvent* );
	void hideEvent( QHideEvent* );

private slots:
	void refresh();

private:
	QRect plotArea() const;
	double xOf( double hz, const QRect &r ) const;

	AudioMeter *meter;
	QTimer timer;
	QElapsedTimer clock, idle;
	QString caption;
	QVector<float> shown;
	quint32 serial;
	int rate;
	qint64 lastTick;
};



// The scopes panel. Only reads the video back while one of its scopes is shown.
class ScopePanel : public QWidget
{
	Q_OBJECT
public:
	// the audio spectrum comes after the four scopes of the video
	enum { SPECTRUM = 4, TYPES = 5 };

	// the meter is the one of the audio output, without it the spectrum stays empty
	ScopePanel( VideoWidget *video, AudioMeter *meter = 0, QWidget *parent = 0 );

	// the scopes shown, one above the other, as ScopeView::Type or SPECTRUM
	QList<int> types() const;
	void setTypes( const QList<int> &list );

public slots:
	void frameChanged() { dirty = true; }

protected:
	void showEvent( QShowEvent* );
	void hideEvent( QHideEvent* );

private slots:
	void tick();
	void checkChanged();

private:
	void showChecked();

	VideoWidget *vw;
	QToolButton *chooser;
	QMenu *menu;
	QCheckBox *checks[TYPES];
	ScopeView *views[4];
	SpectrumView *spectrum;
	QTimer timer;
	bool dirty, grabbing;
};

#endif // SCOPES_H
