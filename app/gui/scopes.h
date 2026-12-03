#ifndef SCOPES_H
#define SCOPES_H

#include <QComboBox>
#include <QImage>
#include <QTimer>
#include <QWidget>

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
	QImage source;
	// the analyzed data
	QImage plot;
	QVector<int> bins[4];
	double clippedLow, clippedHigh;
};



// The scopes panel. Only reads the video back while it is visible.
class ScopePanel : public QWidget
{
	Q_OBJECT
public:
	ScopePanel( VideoWidget *video, QWidget *parent = 0 );

	int type() const { return combo->currentIndex(); }
	void setType( int t ) { combo->setCurrentIndex( t ); }

public slots:
	void frameChanged() { dirty = true; }

protected:
	void showEvent( QShowEvent* );
	void hideEvent( QHideEvent* );

private slots:
	void tick();
	void typeChanged( int t );

private:
	VideoWidget *vw;
	QComboBox *combo;
	ScopeView *view;
	QTimer timer;
	bool dirty, grabbing;
};

#endif // SCOPES_H
