#ifndef VIDEOWIDGET_H
#define VIDEOWIDGET_H

#define GL_GLEXT_PROTOTYPES

#include "engine/frame.h"

#include <QGLFramebufferObject>

#include <QGLWidget>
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



class VideoWidget : public QGLWidget
{
	Q_OBJECT
public:
	VideoWidget( QWidget *parent=0 );
	~VideoWidget();
	
	void controlKeyPressed( bool down );
	// when set, dragging the picture asks for a drag and drop of what is shown
	void setDraggable( bool b );

	// Asynchronous read back of a reduced copy of the displayed frame, for the
	// scopes. Pixels are picked, not averaged, to keep the extreme values.
	// the next click on the video gives its color
	static VideoWidget* instance() { return mainInstance; }
	void startPick();
	void cancelPick();

	bool startScopeGrab( int maxWidth, int maxHeight );
	QImage finishScopeGrab();

public slots:
	void showFrame( Frame *frame );
	void shot();
	void clear();
	
	void showOSDMessage( const QString &text, int duration );
	void showOSDTimer( bool b );

protected :
	void initializeGL();
	void resizeGL( int, int );
	void paintEvent( QPaintEvent *event );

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
	QList<FilterTransform> ovdTransformList, ovdTransformListMousePressed;
	bool leftButtonPressed;
	QPointF mousePressedPoint;
	int ovdTarget;
	
	GLfloat left, right, top, bottom;
	
	OSDMessage osdMessage;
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

	GLuint scopeReadFbo, scopeDrawFbo, scopeRenderBuffer, scopePbo;
	QSize scopeSize;

signals:
	void colorPicked( const QColor &color );
	void pickCancelled();
	void playPause();
	void dragRequested();
	void overlayHovered( int flags );
	void wheelSeek( int );
	void move( int, int );
	void newComposerContext(QGLWidget*);
	void newThumbContext(QGLWidget*);
	void newMetronomContext(QGLWidget*);
	void frameShown( Frame* );

	void toggleFullscreen();

	void valueChanged( int );
	
	void ovdUpdateSignal( QList<OVDUpdateMessage> );
};
#endif // VIDEOWIDGET_H
