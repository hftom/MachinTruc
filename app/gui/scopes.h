#ifndef SCOPES_H
#define SCOPES_H

#include <QCheckBox>
#include <QToolButton>
#include <QMenu>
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



// The scopes panel. Only reads the video back while it is visible.
class ScopePanel : public QWidget
{
	Q_OBJECT
public:
	ScopePanel( VideoWidget *video, QWidget *parent = 0 );

	// the scopes shown, one above the other, as ScopeView::Type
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
	QCheckBox *checks[4];
	ScopeView *views[4];
	QTimer timer;
	bool dirty, grabbing;
};

#endif // SCOPES_H
