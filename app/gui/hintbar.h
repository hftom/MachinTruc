#ifndef HINTBAR_H
#define HINTBAR_H

#include <QLabel>
#include <QList>



// The content of the status bar: what the mouse and the keyboard can do where
// the pointer is. The gesture of the keys held down is highlighted.
class HintBar : public QLabel
{
	Q_OBJECT
public:
	// PREVIEW: a source with in and out points, PICTURE: one without, PLAYER: the picture of the timeline
	enum Context{ NONE, CLIP, CLIPEDGE, GRAPH, PREVIEW, PICTURE, TRACK, CROP, SOURCES, ANIMGRAPH, ANIMKEY, ANIMENDKEY, RULER, TRACKMARGIN, OVERVIEW, EFFECTLIST, PLAYER };

	HintBar( QWidget *parent = 0 );

	// the context is the "hintContext" property of the widget while the pointer is on it
	void watch( QWidget *widget );
	int currentContext() const { return context; }

public slots:
	void setContext( int c );

protected:
	bool eventFilter( QObject *object, QEvent *event );

private:
	struct Hint {
		Hint( Qt::KeyboardModifiers m, const QString &g, const QString &a ) : modifiers( m ), gesture( g ), action( a ) {}
		// the keys to hold, none for the gestures without
		Qt::KeyboardModifiers modifiers;
		QString gesture, action;
	};

	QList<Hint> hints() const;
	// the gestures of the view of the player
	QList<Hint> viewHints() const;
	void setModifiers( Qt::KeyboardModifiers m );
	void update();

	int context;
	Qt::KeyboardModifiers modifiers;
	QList<QObject*> watched;
};

#endif // HINTBAR_H
