#ifndef VIDEOWIDGET_H
#define VIDEOWIDGET_H

#define GL_GLEXT_PROTOTYPES

#include "engine/frame.h"
#include "engine/glworkcontext.h"
#include "engine/textureblit.h"

#include <QOpenGLFramebufferObject>

#include <QOpenGLWidget>
#include <QWheelEvent>
#include <QTimer>
#include <QElapsedTimer>



class OSDTimer : public QObject
{
	Q_OBJECT
public:
	OSDTimer() : show( false ), startAngle( 0 ), arcAngle( 270 ), arcInc( -5 ) {
		backgroundBrush = QBrush( QColor( 0, 0, 0, 168 ) );
		backgroundPen = QPen( QColor( 0, 0, 0, 168 ) );
		transparentBrush = QBrush( QColor( 0, 0, 0, 0 ) );
		timerBackgroundPen = QPen( QColor( 255, 255, 255, 32 ) );
		timerBackgroundPen.setWidth( 8 );
		timerPen = QPen( QColor( 255, 255, 255, 128 ) );
		timerPen.setWidth( 8 );
		
		connect( &timer, SIGNAL(timeout()), this, SLOT(timeOut()) );
	}
	
	void start() {
		drawTime.start();
		timer.start( 40 );
	}
	
	void stop() {
		if ( timer.isActive() ) {
			timer.stop();
			show = false;
			emit update();
		}
	}
	
	void disable() {
		if ( !timer.isActive() )
			return;
		show = false;
		drawTime.restart();
	}
	
	void draw( QPainter *p, int screenWidth, int screenHeight ) {
		if ( !show )
			return;
		p->setPen( backgroundPen );
		p->setBrush( backgroundBrush );
		p->drawRoundedRect( QRectF( screenWidth / 2.0 - 50.0, screenHeight / 2.0 - 50.0, 100.0, 100.0 ), 15, 15, Qt::RelativeSize );
	
		p->setPen( timerBackgroundPen );
		p->setBrush( transparentBrush );
		QRectF r( screenWidth / 2.0 - 30.0, screenHeight / 2.0 - 30.0, 60.0, 60.0 );
		p->drawArc( r, 0, 16 * 360 );
		p->setPen( timerPen );
		p->drawArc( r, startAngle * 16, arcAngle * 16 );
	}
	
private slots:
	void timeOut() {
		if ( drawTime.elapsed() < 300 )
			return;
		startAngle += 10;
		arcAngle += arcInc;
		if ( startAngle >= 360 )
			startAngle = 0;
		if ( arcAngle <= 10 || arcAngle >= 340 )
			arcInc *= -1;
		show = true;
		emit update();
	}
	
private:
	QBrush backgroundBrush;
	QBrush transparentBrush;
	QPen backgroundPen;
	QPen timerBackgroundPen;
	QPen timerPen;
	QTimer timer;
	QElapsedTimer drawTime;
	bool show;
	
	int startAngle, arcAngle;
	int arcInc;
	
signals:
	void update();
};



class OSDMessage : public QObject
{
	Q_OBJECT
public:
	OSDMessage() : messageDuration( 1 ) {
		backgroundBrush = QBrush( QColor( 0, 0, 0, 168 ) );
		backgroundPen = QPen( QColor( 0, 0, 0, 168 ) );
		foregroundPen = QPen( QColor( "white" ) );
		font = QFont("Arial", 18);
		
		timer.setSingleShot( true );
		connect( &timer, SIGNAL(timeout()), this, SLOT(timeOut()) );
	}
	// duration in seconds, 0 => unlimited
	void setMessage( const QString &text, int duration ) {
		timer.stop();
		message = text;
		if ( !message.isEmpty() && duration )
			timer.start( duration * 1000 );
		emit update();
	}
	
	void draw( QPainter *p, int screenWidth, int screenHeight ) {
		if ( message.isEmpty() )
			return;
		p->setFont( font );
		p->setPen( backgroundPen );
		p->setBrush( backgroundBrush );
		QRectF dest = QRectF( 0, 0, screenWidth, screenHeight );
		QRectF r = p->boundingRect( dest, Qt::AlignLeft, message );
		r.moveTop( screenHeight - r.height() );
		p->drawRect( r );
		p->setPen( foregroundPen );
		p->drawText( r, Qt::AlignLeft, message );
	}
	
private slots:
	void timeOut() {
		message = "";
		emit update();
	}
	
private:
	QString message;
	int messageDuration;
	
	QBrush backgroundBrush;
	QPen backgroundPen;
	QPen foregroundPen;
	QFont font;
	QTimer timer;
	
signals:
	void update();
};


// A label in the corner of the picture, shown for a moment and then fading out,
// to tell what the player has just switched to.
class ModeBadge : public QObject
{
	Q_OBJECT
public:
	ModeBadge() : alpha( 0 ) {
		timer.setSingleShot( true );
		connect( &timer, SIGNAL(timeout()), this, SLOT(fadeStep()) );
	}
	void show( const QString &t, const QColor &c ) {
		text = t;
		color = c;
		alpha = 1.0;
		timer.start( HOLD );
		emit update();
	}
	void clear() {
		timer.stop();
		alpha = 0;
		emit update();
	}
	void draw( QPainter *p ) {
		if ( alpha <= 0 || text.isEmpty() )
			return;
		QFont font( "Arial", 11 );
		font.setBold( true );
		p->save();
		p->setFont( font );
		p->setOpacity( alpha );
		QRectF r = p->boundingRect( QRectF(), Qt::AlignLeft, text ).adjusted( -8, -3, 8, 3 );
		r.moveTopLeft( QPointF( 6, 6 ) );
		QColor back = color;
		back.setAlpha( 200 );
		p->setPen( Qt::NoPen );
		p->setBrush( back );
		p->drawRoundedRect( r, 4, 4 );
		p->setPen( QColor( 20, 20, 20 ) );
		p->drawText( r, Qt::AlignCenter, text );
		p->restore();
	}

private slots:
	void fadeStep() {
		alpha -= 1.0 / FADESTEPS;
		if ( alpha > 0 )
			timer.start( FADE / FADESTEPS );
		else
			alpha = 0;
		emit update();
	}

private:
	enum { HOLD = 1400, FADE = 500, FADESTEPS = 10 };
	QString text;
	QColor color;
	double alpha;
	QTimer timer;

signals:
	void update();
};



class VideoWidget : public QOpenGLWidget
{
	Q_OBJECT
public:
	VideoWidget( QWidget *parent=0 );
	~VideoWidget();
	
	void controlKeyPressed( bool down );
	// when set, dragging the picture asks for a drag and drop of what is shown
	void setDraggable( bool b );
	// a thin frame on the edge of the picture, to tell what the player shows (none if invalid)
	void setModeFrame( const QColor &color );
	// a label in the corner, for a moment
	void showModeBadge( const QString &text, const QColor &color );
	// The view of the picture can be zoomed, to place what is drawn on it: Shift and the wheel, at the pointer. Once zoomed, a drag
	// with Shift moves it, and a click with Shift shows the whole picture again. Nothing is changed in the picture itself.
	double viewZoom() const { return zoom; }
	void zoomView( double factor, const QPointF &anchor );
	void resetView();

	// Asynchronous read back of a reduced copy of the displayed frame, for the
	// scopes. Pixels are picked, not averaged, to keep the extreme values.
	// the next click on the video gives its color
	static VideoWidget* instance() { return mainInstance; }
	void startPick();
	void cancelPick();

	bool startScopeGrab( int maxWidth, int maxHeight );
	QImage finishScopeGrab();

public slots:
	void applyPendingOvd();
	void showFrame( Frame *frame );
	void shot();
	void clear();
	
	void showOSDMessage( const QString &text, int duration );
	void showOSDTimer( bool b );

protected :
	void initializeGL();
	void resizeGL( int, int );
	void paintGL();

	void wheelEvent( QWheelEvent * event );
	void mousePressEvent( QMouseEvent * event );
	void mouseMoveEvent( QMouseEvent * event );
	void mouseReleaseEvent( QMouseEvent * event );
	void leaveEvent( QEvent *event );

private:
	void openglDraw();
	void drawOVD( QPainter *painter, bool nonSquare );
	bool cursorInside( QPointF cursorPos );
	void ovdUpdate( FrameSample *frameSample, QPointF cursorPos );
	QImage lastImage();

	double lastFrameRatio;
	Frame *lastFrame;
	QPen whiteDash;
	QPolygonF ovdPoints, ovdPointsMousePressed;
	// where the handle of the point of the effect is, in the widget
	QPointF ovdPointer;
	QList<FilterTransform> ovdTransformList, ovdTransformListMousePressed;
	bool leftButtonPressed;
	// the last move of a handle, not yet applied
	bool ovdPending = false;
	QPointF ovdPendingPos;
	bool ovdDragging;
	QPointF mousePressedPoint;
	int ovdTarget;
	
	GLfloat left, right, top, bottom;
	
	OSDMessage osdMessage;
	ModeBadge modeBadge;
	QColor modeFrame;
	OSDTimer osdTimer;
	bool playing;
	
	bool glInitialized;
	bool picking;
	bool keepRatio;
	bool draggable;
	// of the overlay under the pointer, 0 if none
	int overlayFlags;
	void setOverlayFlags( int flags );
	static VideoWidget *mainInstance;
	QColor colorAt( const QPointF &pos );
	// the size of the picture in the widget, at the current zoom
	QSizeF pictureSize() const;
	// the zoomed picture covers the widget as far as it can
	void clampView();
	// the middle of the picture, in the widget
	QPointF viewCenter() const { return QPointF( width() / 2.0, height() / 2.0 ) + viewOffset; }
	double zoom;
	QPointF viewOffset, panPressed, panOffset;
	bool panning, panned;

	GLuint scopeReadFbo, scopeDrawFbo, scopeRenderBuffer, scopePbo;
	QSize scopeSize;
	// draws the picture, made in the context of the widget
	TextureBlit *blit;

signals:
	void colorPicked( const QColor &color );
	void pickCancelled();
	void playPause();
	void dragRequested();
	void overlayHovered( int flags );
	void wheelSeek( int );
	void move( int, int );
	void newComposerContext(GLWorkContext*);
	void newThumbContext(GLWorkContext*);
	void newMetronomContext(GLWorkContext*);
	void frameShown( Frame* );

	void toggleFullscreen();

	void valueChanged( int );
	
	void ovdUpdateSignal( QList<OVDUpdateMessage> );
	// a handle of an effect is about to change its settings, and is released: one step of the history
	void ovdDragStarted( QSharedPointer<GLFilter> );
	void ovdDragFinished();
};
#endif // VIDEOWIDGET_H
