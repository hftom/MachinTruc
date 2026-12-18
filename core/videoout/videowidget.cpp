#include <QPainterPath>
#include <stdio.h>
#include <sys/time.h>
#include <math.h>

#include <QTransform>
#include <QThread>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QApplication>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileSystemModel>
#include <QStyle>

#include "videoout/videowidget.h"

#include <QOpenGLContext>

namespace {
class SimpleFileIconProvider : public QFileIconProvider {
public:
    QIcon icon( IconType ) const override { return QApplication::style()->standardIcon( QStyle::SP_FileIcon ); }
    QIcon icon( const QFileInfo & ) const override { return QApplication::style()->standardIcon( QStyle::SP_FileIcon ); }
};
void configureFileDialog( QFileDialog &dialog ) {
    dialog.setOption( QFileDialog::DontUseNativeDialog, true );
    dialog.setOption( QFileDialog::DontUseCustomDirectoryIcons, true );
    dialog.setViewMode( QFileDialog::Detail );
    QFileSystemModel *model = dialog.findChild<QFileSystemModel*>();
    if ( model ) model->setIconProvider( new SimpleFileIconProvider );
}
}

#define OVDTOPLEFT 1
#define OVDTOPRIGHT 2
#define OVDBOTTOMRIGHT 3
#define OVDBOTTOMLEFT 4
#define OVDZOOMCENTER 5
#define OVDINSIDE 6
#define OVDOUTSIDE 7
// middles of the sides, in the order of the polygon
#define OVDTOP 8
#define OVDRIGHT 9
#define OVDBOTTOM 10
#define OVDLEFT 11
// the handle of a point which goes by itself
#define OVDPOINTER 12



VideoWidget *VideoWidget::mainInstance = NULL;



VideoWidget::VideoWidget( QWidget *parent ) : QOpenGLWidget( parent ),
	lastFrameRatio( 16./9. ),
	lastFrame( NULL ),
	leftButtonPressed( false ),
	ovdDragging( false ),
	ovdTarget( 0 ),
	playing( false ),
	glInitialized(false),
	picking( false ),
	keepRatio( false ),
	draggable( false ),
	overlayFlags( 0 ),
	scopeReadFbo( 0 ),
	scopeDrawFbo( 0 ),
	scopeRenderBuffer( 0 ),
	scopePbo( 0 ),
	zoom( 1.0 ),
	panning( false ),
	panned( false )
{
	mainInstance = this;
	QSurfaceFormat fmt = format();
	fmt.setSamples( 4 );
	setFormat( fmt );
	setAttribute( Qt::WA_OpaquePaintEvent );
	setAutoFillBackground( false );
	
	connect( &osdMessage, SIGNAL(update()), this, SLOT(update()) );
	connect( &osdTimer, SIGNAL(update()), this, SLOT(update()) );
	connect( &modeBadge, SIGNAL(update()), this, SLOT(update()) );
	
	whiteDash.setStyle( Qt::CustomDashLine );
	QVector<qreal> dashes;
	dashes << 5 << 5;
	whiteDash.setDashPattern( dashes );
	whiteDash.setColor( "white" );
	
	setMouseTracking( true );
}



VideoWidget::~VideoWidget()
{
	if ( mainInstance == this )
		mainInstance = NULL;
}



void VideoWidget::startPick()
{
	picking = true;
	setCursor( QCursor( Qt::CrossCursor ) );
}



void VideoWidget::cancelPick()
{
	picking = false;
	setCursor( QCursor( Qt::ArrowCursor ) );
}



// average color of a few pixels of the displayed frame, invalid outside of it
QColor VideoWidget::colorAt( const QPointF &pos )
{
	if ( !lastFrame || !lastFrame->fbo() )
		return QColor();

	// where the frame is drawn, see openglDraw
	double w = width(), h = height();
	double fw = w * fabs( right - left ) / 2.0 * zoom, fh = h * fabs( bottom - top ) / 2.0 * zoom;
	double u = (pos.x() - viewOffset.x() - (w - fw) / 2.0) / fw;
	double v = (pos.y() - viewOffset.y() - (h - fh) / 2.0) / fh;
	if ( u < 0 || u >= 1 || v < 0 || v >= 1 )
		return QColor();

	makeCurrent();
	int tw = lastFrame->fbo()->width(), th = lastFrame->fbo()->height();
	int size = 5;
	int x = qBound( 0, (int)(u * tw) - size / 2, qMax( 0, tw - size ) );
	// rows are bottom up
	int y = qBound( 0, (int)((1.0 - v) * th) - size / 2, qMax( 0, th - size ) );
	unsigned char data[5 * 5 * 4];
	GLuint fb;
	glGenFramebuffers( 1, &fb );
	glBindFramebuffer( GL_FRAMEBUFFER, fb );
	glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, lastFrame->fbo()->texture(), 0 );
	glReadPixels( x, y, size, size, GL_RGBA, GL_UNSIGNED_BYTE, data );
	glBindFramebuffer( GL_FRAMEBUFFER, defaultFramebufferObject() );
	glDeleteFramebuffers( 1, &fb );

	int r = 0, g = 0, b = 0;
	for ( int i = 0; i < size * size; ++i ) {
		r += data[i * 4];
		g += data[i * 4 + 1];
		b += data[i * 4 + 2];
	}
	int n = size * size;
	return QColor( (r + n / 2) / n, (g + n / 2) / n, (b + n / 2) / n );
}



void VideoWidget::initializeGL()
{
	glEnable(GL_MULTISAMPLE);

	if (!glInitialized) {
		glInitialized = true;
		
		// the contexts of the threads of the engine see the textures of this one
		QSurfaceFormat fmt = context()->format();
		fmt.setSamples( 0 );
		emit newComposerContext( new GLWorkContext( context(), fmt, this ) );
		// the thumbnails have their own
		emit newThumbContext( new GLWorkContext( NULL, fmt, this ) );
		emit newMetronomContext( new GLWorkContext( context(), fmt, this ) );
	}
}



void VideoWidget::resizeGL( int width, int height )
{
	glViewport( 0, 0, width, height );
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0.0, width, 0.0, height, -1.0, 1.0);
	glMatrixMode(GL_MODELVIEW);
}



void VideoWidget::openglDraw()
{
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	
	// The state of this context is not ours alone: QPainter (the overlays of the previous paint) and the
	// composition of the window by Qt leave theirs, and the fixed pipeline below would draw the picture with it.
	glUseProgram( 0 );
	glBindBuffer( GL_ARRAY_BUFFER, 0 );
	glDisable( GL_BLEND );
	glDisable( GL_DEPTH_TEST );
	glDisable( GL_SCISSOR_TEST );
	glDisable( GL_STENCIL_TEST );
	glDisable( GL_CULL_FACE );
	glColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
	glActiveTexture( GL_TEXTURE0 );
	glColor4f( 1.0f, 1.0f, 1.0f, 1.0f );
	glTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE );

	glClearColor( 0.2f, 0.2f, 0.2f, 0.0f );
	glEnable( GL_TEXTURE_2D );
	
	int w = width();
	int h = height();

	glViewport( 0, 0, w, h );
	glMatrixMode( GL_PROJECTION );
	glLoadIdentity();
	glOrtho( 0.0, w, 0.0, h, -1.0, 1.0 );
	glMatrixMode( GL_MODELVIEW );

	GLfloat war = (GLfloat)w / (GLfloat)h;

	if ( war < lastFrameRatio ) {
		left = -1.0;
		right = 1.0;
		bottom = war / lastFrameRatio;
		top = -bottom;
	}
	else {
		top = -1.0;
		bottom = 1.0;
		right = lastFrameRatio / war;
		left = -right;
	}

	glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
	glPushMatrix();
	// the widget may have changed of size; the rows go upward here
	clampView();
	glTranslatef( w / 2.0 + viewOffset.x(), h / 2.0 - viewOffset.y(), 0 );
	glScalef( w / 2.0 * zoom, h / 2.0 * zoom, 1.0 );
	
	if ( lastFrame && lastFrame->fbo() ) {
		glBindTexture( GL_TEXTURE_2D, lastFrame->fbo()->texture() );
		glBegin( GL_QUADS );
			glTexCoord2f( 0, 0 );
			glVertex3f( left, top, 0 );
			glTexCoord2f( 0, 1 );
			glVertex3f( left, bottom, 0 );
			glTexCoord2f( 1, 1 );
			glVertex3f( right, bottom, 0 );
			glTexCoord2f( 1, 0 );
			glVertex3f( right, top, 0 );
		glEnd();
	}

	glPopMatrix();
	
	glDisable( GL_TEXTURE_2D );
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
}



void VideoWidget::paintGL()
{
	openglDraw();
	
	QPainter painter( this );
	painter.setRenderHint( QPainter::Antialiasing );
	
	if ( !playing && lastFrame && lastFrame->sample ) {
		drawOVD( &painter, qAbs( lastFrame->glSAR - 1.0 ) > 1e-3 );
	}
	
	osdMessage.draw( &painter, width(), height() );
	osdTimer.draw( &painter, width(), height() );
	if ( modeFrame.isValid() ) {
		painter.setRenderHint( QPainter::Antialiasing, false );
		painter.setPen( QPen( modeFrame, 2 ) );
		painter.setBrush( Qt::NoBrush );
		painter.drawRect( QRect( 1, 1, width() - 2, height() - 2 ) );
	}
	modeBadge.draw( &painter );
	if ( zoom > 1.0 ) {
		QString text = QString( "%1 %" ).arg( qRound( zoom * 100 ) );
		QFont font = painter.font();
		font.setBold( true );
		painter.setFont( font );
		QRectF r = painter.boundingRect( QRectF(), Qt::AlignLeft, text ).adjusted( -6, -2, 6, 2 );
		r.moveTopRight( QPointF( width() - 6, 6 ) );
		painter.setPen( Qt::NoPen );
		painter.setBrush( QColor( 210, 0, 0 ) );
		painter.drawRoundedRect( r, 4, 4 );
		painter.setPen( Qt::white );
		painter.drawText( r, Qt::AlignCenter, text );
	}
}



void VideoWidget::setModeFrame( const QColor &color )
{
	if ( color == modeFrame )
		return;
	modeFrame = color;
	update();
}



void VideoWidget::showModeBadge( const QString &text, const QColor &color )
{
	if ( text.isEmpty() )
		modeBadge.clear();
	else
		modeBadge.show( text, color );
}



void VideoWidget::showFrame( Frame *frame )
{
	lastFrameRatio = frame->glSAR * (double)frame->glWidth / (double)frame->glHeight;
	lastFrame = frame;
	osdTimer.disable();
	update();
	emit frameShown( frame );
}



void VideoWidget::clear()
{
	lastFrame = NULL;
	lastFrameRatio = 16. / 9.;
	resetView();
}



void VideoWidget::showOSDMessage( const QString &text, int duration )
{
	osdMessage.setMessage( text, duration );
}



void VideoWidget::showOSDTimer( bool b )
{
	if ( b )
		osdTimer.start();
	else
		osdTimer.stop();
	playing = b;
	update();
}



QImage VideoWidget::lastImage()
{
	// no picture, or one which is not a texture (it was dropped, or is the one of a source)
	if ( !lastFrame || !lastFrame->fbo() )
		return QImage();
	
	makeCurrent();
	
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glEnable( GL_TEXTURE_2D );
	
	int h = lastFrame->glHeight;
	int w = lastFrame->glWidth * lastFrame->glSAR;
	QOpenGLFramebufferObject fb( w, h );
	fb.bind();
	glViewport( 0, 0, w, h );
	glMatrixMode( GL_PROJECTION );
	glLoadIdentity();
	glOrtho( 0.0, w, 0.0, h, -1.0, 1.0 );
	glMatrixMode( GL_MODELVIEW );
	glActiveTexture( GL_TEXTURE0 );
	glBindTexture( GL_TEXTURE_2D, lastFrame->fbo()->texture() );
	glBegin( GL_QUADS );
		glTexCoord2f( 0, 0 );
		glVertex3f( 0, 0, 0.);
		glTexCoord2f( 0, 1 );
		glVertex3f( 0, h, 0.);
		glTexCoord2f( 1, 1 );
		glVertex3f( w, h, 0.);
		glTexCoord2f( 1, 0 );
		glVertex3f( w, 0, 0.);
	glEnd();
	fb.release();
	
	glDisable( GL_TEXTURE_2D );
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	return fb.toImage();
}



bool VideoWidget::startScopeGrab( int maxWidth, int maxHeight )
{
	if ( !lastFrame || !lastFrame->fbo() )
		return false;

	makeCurrent();
	int w = lastFrame->fbo()->width(), h = lastFrame->fbo()->height();
	QSize size( qMin( w, maxWidth ), qMin( h, maxHeight ) );

	if ( !scopePbo ) {
		glGenFramebuffers( 1, &scopeReadFbo );
		glGenFramebuffers( 1, &scopeDrawFbo );
		glGenRenderbuffers( 1, &scopeRenderBuffer );
		glGenBuffers( 1, &scopePbo );
	}
	if ( size != scopeSize ) {
		scopeSize = size;
		glBindRenderbuffer( GL_RENDERBUFFER, scopeRenderBuffer );
		glRenderbufferStorage( GL_RENDERBUFFER, GL_RGBA8, size.width(), size.height() );
		glBindRenderbuffer( GL_RENDERBUFFER, 0 );
		glBindFramebuffer( GL_FRAMEBUFFER, scopeDrawFbo );
		glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, scopeRenderBuffer );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, scopePbo );
		glBufferData( GL_PIXEL_PACK_BUFFER, size.width() * size.height() * 4, NULL, GL_STREAM_READ );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, 0 );
	}

	glBindFramebuffer( GL_READ_FRAMEBUFFER, scopeReadFbo );
	glFramebufferTexture2D( GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, lastFrame->fbo()->texture(), 0 );
	glBindFramebuffer( GL_DRAW_FRAMEBUFFER, scopeDrawFbo );
	glBlitFramebuffer( 0, 0, w, h, 0, 0, size.width(), size.height(), GL_COLOR_BUFFER_BIT, GL_NEAREST );
	// don't keep a hand on the frame texture
	glFramebufferTexture2D( GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0 );

	glBindFramebuffer( GL_READ_FRAMEBUFFER, scopeDrawFbo );
	glBindBuffer( GL_PIXEL_PACK_BUFFER, scopePbo );
	glReadPixels( 0, 0, size.width(), size.height(), GL_BGRA, GL_UNSIGNED_BYTE, NULL );
	glBindBuffer( GL_PIXEL_PACK_BUFFER, 0 );
	glBindFramebuffer( GL_FRAMEBUFFER, defaultFramebufferObject() );
	glFlush();
	return true;
}



QImage VideoWidget::finishScopeGrab()
{
	if ( !scopePbo || scopeSize.isEmpty() )
		return QImage();

	makeCurrent();
	QImage img( scopeSize, QImage::Format_RGB32 );
	glBindBuffer( GL_PIXEL_PACK_BUFFER, scopePbo );
	void *data = glMapBuffer( GL_PIXEL_PACK_BUFFER, GL_READ_ONLY );
	if ( data ) {
		// rows are bottom up
		int line = scopeSize.width() * 4;
		for ( int y = 0; y < scopeSize.height(); ++y )
			memcpy( img.scanLine( scopeSize.height() - 1 - y ), (const uchar*)data + y * line, line );
		glUnmapBuffer( GL_PIXEL_PACK_BUFFER );
	}
	else
		img = QImage();
	glBindBuffer( GL_PIXEL_PACK_BUFFER, 0 );
	return img;
}



void VideoWidget::shot()
{
	QImage img = lastImage();
	if ( img.isNull() ) {
		return;
	}

	QFileDialog dialog( this, tr("Save current image") );
	dialog.setAcceptMode( QFileDialog::AcceptSave );
	configureFileDialog( dialog );
	if ( dialog.exec() != QDialog::Accepted )
		return;
	QString file = dialog.selectedFiles().value( 0 );
	if ( file.isEmpty() ) {
		return;
	}

	QFileInfo fi( file );
	QString suffix = fi.suffix();
	QString path = fi.absoluteFilePath();
	if ( !suffix.isEmpty() ) {
		path.truncate( path.length() - suffix.length() - 1 );
	}
	path += ".png";
	img.save(path);
}



void VideoWidget::wheelEvent( QWheelEvent * event )
{
	event->accept();
	if ( event->modifiers() & Qt::ShiftModifier ) {
		// some platforms make a horizontal wheel of it
		int delta = event->angleDelta().y() ? event->angleDelta().y() : event->angleDelta().x();
		zoomView( pow( 1.25, delta / 120.0 ), event->position() );
		return;
	}
	emit wheelSeek( event->angleDelta().y() < 0 ? -1 : 1 );
}



QSizeF VideoWidget::pictureSize() const
{
	double w = width(), h = height();
	if ( h <= 0 || w <= 0 )
		return QSizeF();
	QSizeF fit = w / h < lastFrameRatio ? QSizeF( w, w / lastFrameRatio ) : QSizeF( h * lastFrameRatio, h );
	return fit * zoom;
}



void VideoWidget::clampView()
{
	QSizeF picture = pictureSize();
	double x = qMax( 0.0, (picture.width() - width()) / 2.0 ), y = qMax( 0.0, (picture.height() - height()) / 2.0 );
	viewOffset = QPointF( qBound( -x, viewOffset.x(), x ), qBound( -y, viewOffset.y(), y ) );
}



void VideoWidget::zoomView( double factor, const QPointF &anchor )
{
	// not while something is dragged: the points it started from would move
	if ( leftButtonPressed )
		return;
	double previous = zoom;
	zoom = qBound( 1.0, zoom * factor, 8.0 );
	if ( zoom < 1.01 )
		zoom = 1.0;
	// what is under the anchor stays there
	QPointF from = anchor - QPointF( width() / 2.0, height() / 2.0 );
	viewOffset = from - (from - viewOffset) * (zoom / previous);
	clampView();
	update();
}



void VideoWidget::resetView()
{
	zoom = 1.0;
	viewOffset = QPointF();
	update();
}


#define CURSORDISTANCE 12
void VideoWidget::mouseMoveEvent( QMouseEvent * event )
{
	if ( panning ) {
		QPointF moved = event->localPos() - panPressed;
		panned = panned || moved.manhattanLength() >= QApplication::startDragDistance();
		if ( panned ) {
			viewOffset = panOffset + moved;
			clampView();
			update();
		}
		return;
	}
	if ( picking )
		return;
	if ( draggable ) {
		if ( leftButtonPressed && (QPointF( event->pos() ) - mousePressedPoint).manhattanLength() >= QApplication::startDragDistance() ) {
			// the release of the button goes to the drag and drop
			leftButtonPressed = false;
			emit dragRequested();
		}
		return;
	}
	int target = 0;
	int flags = 0;
	if ( !playing && lastFrame && lastFrame->sample ) {
		for ( int i = 0; i < lastFrame->sample->frames.count(); ++i ) {
			Frame *f = lastFrame->sample->frames[i]->frame ;
			if ( f && f->glOVD ) {
				flags = f->glOVD;
				if ( leftButtonPressed ) {
					keepRatio = event->modifiers() & Qt::ShiftModifier;
					// once for a series of moves, with the last position: each one makes the picture
					// of the effect, a handle must not follow the mouse with the delay of the moves
					// which came before
					if ( ovdTarget > 0 ) {
						ovdPendingPos = event->pos();
						if ( !ovdPending ) {
							ovdPending = true;
							QTimer::singleShot( 0, this, SLOT(applyPendingOvd()) );
						}
					}
					return;
				}
				if ( event->modifiers() & Qt::ControlModifier ) {
					bool inside = cursorInside( event->pos() );
					if ( inside ) {
						if ( f->glOVD & FilterTransform::SCALE ) {
							setCursor( QCursor(Qt::SizeAllCursor) );
							target = OVDZOOMCENTER;
						}
					}
					else {
						setCursor( QCursor(Qt::PointingHandCursor) );
						target = OVDOUTSIDE;
					}					
				}
				else {
					if ( (f->glOVD & FilterTransform::POINTER) && qAbs((ovdPointer - event->pos()).manhattanLength()) < CURSORDISTANCE ) {
						setCursor( QCursor(Qt::SizeAllCursor) );
						target = OVDPOINTER;
					}
					if ( !target && (f->glOVD & FilterTransform::SCALE) && ovdPoints.count() >= 4 ) {
						if ( qAbs((ovdPoints[0] - event->pos()).manhattanLength()) < CURSORDISTANCE ) {
							setCursor( QCursor(Qt::SizeAllCursor) );
							target = OVDTOPLEFT;
						}
						else if ( qAbs((ovdPoints[2] - event->pos()).manhattanLength()) < CURSORDISTANCE ) {
							setCursor( QCursor(Qt::SizeAllCursor) );
							target = OVDBOTTOMRIGHT;
						}
						else if ( qAbs((ovdPoints[1] - event->pos()).manhattanLength()) < CURSORDISTANCE ) {
							setCursor( QCursor(Qt::SizeAllCursor) );
							target = OVDTOPRIGHT;
						}
						else if ( qAbs((ovdPoints[3] - event->pos()).manhattanLength()) < CURSORDISTANCE ) {
							setCursor( QCursor(Qt::SizeAllCursor) );
							target = OVDBOTTOMLEFT;
						}
					}
					if ( !target && (f->glOVD & FilterTransform::STRETCH) && ovdPoints.count() >= 4 ) {
						for ( int k = 0; k < 4; ++k ) {
							QPointF middle = (ovdPoints[k] + ovdPoints[(k + 1) % 4]) / 2.0;
							if ( qAbs((middle - event->pos()).manhattanLength()) < CURSORDISTANCE ) {
								QPointF side = ovdPoints[(k + 1) % 4] - ovdPoints[k];
								setCursor( QCursor( qAbs( side.x() ) > qAbs( side.y() ) ? Qt::SizeVerCursor : Qt::SizeHorCursor ) );
								target = OVDTOP + k;
								break;
							}
						}
					}
					if ( !target && cursorInside( event->pos() ) ) {
						setCursor( QCursor(Qt::PointingHandCursor) );
						target = OVDINSIDE;
					}
				}
				
				break;
			}
		}
	}
	
	setOverlayFlags( flags );
	ovdTarget = target;
	if ( ovdTarget == 0 && cursor().shape() != Qt::ArrowCursor )
		setCursor( QCursor(Qt::ArrowCursor) );
}



void VideoWidget::controlKeyPressed( bool down )
{
	QMouseEvent event( QEvent::MouseMove, mapFromGlobal( QCursor::pos() ), Qt::NoButton, Qt::NoButton, down ? Qt::ControlModifier : Qt::NoModifier );
	mouseMoveEvent( &event );
}



void VideoWidget::setOverlayFlags( int flags )
{
	if ( flags == overlayFlags )
		return;
	overlayFlags = flags;
	emit overlayHovered( flags );
}



void VideoWidget::leaveEvent( QEvent *event )
{
	setOverlayFlags( 0 );
	QOpenGLWidget::leaveEvent( event );
}



void VideoWidget::setDraggable( bool b )
{
	if ( b == draggable )
		return;
	draggable = b;
	if ( b )
		setCursor( QCursor( Qt::OpenHandCursor ) );
	else
		unsetCursor();
}



void VideoWidget::mousePressEvent( QMouseEvent * event )
{
	if ( picking ) {
		if ( event->button() == Qt::LeftButton ) {
			QColor color = colorAt( event->pos() );
			// clicks beside the image are ignored
			if ( color.isValid() ) {
				cancelPick();
				emit colorPicked( color );
			}
		}
		else {
			cancelPick();
			emit pickCancelled();
		}
		return;
	}
	// Shift before the click is for the view, once zoomed; pressed while a handle is dragged it keeps the proportions
	if ( event->button() == Qt::LeftButton && (event->modifiers() & Qt::ShiftModifier) && zoom > 1.0 ) {
		panning = true;
		panned = false;
		panPressed = event->localPos();
		panOffset = viewOffset;
		return;
	}
	if ( (event->button() & Qt::LeftButton) && !panning ) {
		leftButtonPressed = true;
		mousePressedPoint = QPointF( event->pos() );
		ovdPointsMousePressed = ovdPoints;
		ovdTransformListMousePressed = ovdTransformList;
	}
}



void VideoWidget::applyPendingOvd()
{
	if ( !ovdPending )
		return;
	ovdPending = false;
	if ( !leftButtonPressed || ovdTarget <= 0 || !lastFrame || !lastFrame->sample )
		return;
	for ( int i = 0; i < lastFrame->sample->frames.count(); ++i ) {
		Frame *f = lastFrame->sample->frames[i]->frame;
		if ( f && f->glOVD ) {
			ovdUpdate( lastFrame->sample->frames[i], ovdPendingPos );
			return;
		}
	}
}



void VideoWidget::mouseReleaseEvent( QMouseEvent * event )
{
	if ( panning && event->button() == Qt::LeftButton ) {
		// a click, not a move: the whole picture again
		if ( !panned )
			resetView();
		panning = false;
		return;
	}
	// the last move is not lost
	applyPendingOvd();
	leftButtonPressed = false;
	if ( ovdDragging ) {
		ovdDragging = false;
		emit ovdDragFinished();
	}
}



void VideoWidget::drawOVD( QPainter *painter, bool nonSquare )
{
	for ( int i = 0; i < lastFrame->sample->frames.count(); ++i ) {
		Frame *f = lastFrame->sample->frames[i]->frame ;
		if ( f && f->glOVD > 0 ) {
			ovdTransformList = f->glOVDTransformList;
			// from the space of the rectangle to the widget
			auto toWidget = [&]( QPolygonF points ) {
				for ( int j = 0; j < f->glOVDTransformList.count(); ++j ) {
					FilterTransform ft = f->glOVDTransformList.at( j );
					switch ( ft.transformType ) {
						case FilterTransform::SCALE:
						case FilterTransform::NERATIO: {
							points = QTransform::fromScale( ft.v1, ft.v2 ).map( points );
							break;
						}
						case FilterTransform::TRANSLATE: {
							points = QTransform::fromTranslate( ft.v1, ft.v2 ).map( points );
							break;
						}
						case FilterTransform::ROTATE: {
							if ( nonSquare )
								points = QTransform::fromScale( lastFrame->glSAR, 1.0 ).map( points );
							points = QTransform().rotateRadians( -ft.v1 ).map( points );
							if ( nonSquare )
								points = QTransform::fromScale( 1.0 / lastFrame->glSAR, 1.0 ).map( points );
							break;
						}
					}
				}
				if ( nonSquare )
					points = QTransform::fromScale( lastFrame->glSAR, 1.0 ).map( points );
				double sc = (double)width() / (lastFrame->glSAR * lastFrame->glWidth) * right * zoom;
				points = QTransform::fromScale( sc, sc ).map( points );
				return QTransform::fromTranslate( viewCenter().x(), viewCenter().y() ).map( points );
			};
			ovdPoints = toWidget( QPolygonF( f->glOVDRect ) );
			if ( f->glOVD & FilterTransform::POINTER ) {
				QPolygonF point;
				point << f->glOVDPoint;
				ovdPointer = toWidget( point ).first();
			}

			if ( f->glOVD & FilterTransform::DIM ) {
				QPainterPath outside;
				outside.addRect( rect() );
				outside.addPolygon( ovdPoints );
				outside.closeSubpath();
				painter->fillPath( outside, QColor( 0, 0, 0, 150 ) );
			}

			painter->setPen( "black" );
			painter->drawPolygon( ovdPoints );
			painter->setPen( whiteDash );
			painter->drawPolygon( ovdPoints );
			// handles on the corners of what can be resized, and on the sides
			// when width and height can be changed apart
			if ( f->glOVD & FilterTransform::SCALE ) {
				painter->setPen( Qt::black );
				painter->setBrush( Qt::white );
				for ( int k = 0; k < 4; ++k ) {
					painter->drawRect( QRectF( ovdPoints[k] - QPointF( 3, 3 ), QSizeF( 6, 6 ) ) );
					if ( f->glOVD & FilterTransform::STRETCH ) {
						QPointF middle = (ovdPoints[k] + ovdPoints[(k + 1) % 4]) / 2.0;
						painter->drawRect( QRectF( middle - QPointF( 3, 3 ), QSizeF( 6, 6 ) ) );
					}
				}
				painter->setBrush( Qt::NoBrush );
			}
			if ( f->glOVD & FilterTransform::POINTER ) {
				// the point which the pointer goes to, which is not on the box
				painter->setPen( Qt::black );
				painter->setBrush( QColor( 255, 176, 0 ) );
				painter->drawEllipse( ovdPointer, 5, 5 );
				painter->setBrush( Qt::NoBrush );
			}
			break;
		}
	}
}



void VideoWidget::ovdUpdate( FrameSample *frameSample, QPointF cursorPos )
{	
	bool nonSquare = qAbs( lastFrame->glSAR - 1.0 ) > 1e-3;
	QPolygonF polygon = ovdPointsMousePressed;
	polygon.append( mousePressedPoint );
	polygon.append( cursorPos );

	polygon = QTransform::fromTranslate( -viewCenter().x(), -viewCenter().y() ).map( polygon );
	double sc = (double)width() / (lastFrame->glSAR * lastFrame->glWidth) * right * zoom;
	polygon = QTransform::fromScale( 1.0 / sc, 1.0 / sc ).map( polygon );
	if ( nonSquare )
		polygon = QTransform::fromScale( 1.0 / lastFrame->glSAR, 1.0 ).map( polygon );	
	
	double t1 = 0.0, t2 = 0.0;
	double s1 = 1.0, s2 = 1.0;
	double angle = 0.0;
	bool stretchable = frameSample->frame && (frameSample->frame->glOVD & FilterTransform::STRETCH);
	bool onSide = ovdTarget >= OVDTOP && ovdTarget <= OVDLEFT;
	QPolygonF current = polygon;
	
	for ( int j = ovdTransformListMousePressed.count() - 1; j >= 0; --j ) {
		FilterTransform ft = ovdTransformListMousePressed.at( j );
		switch ( ft.transformType ) {
			case FilterTransform::NERATIO: {
				polygon = QTransform::fromScale( 1.0 / ft.v1, 1.0 / ft.v2 ).map( polygon );
				break;
			}
			case FilterTransform::SCALE: {
				polygon = QTransform::fromScale( 1.0 / ft.v1, 1.0 / ft.v2 ).map( polygon );
				if ( (ovdTarget >= OVDTOPLEFT && ovdTarget <= OVDZOOMCENTER) || onSide ) {
					current = polygon;
				}
				s1 = ft.v1;
				s2 = ft.v2;
				break;
			}
			case FilterTransform::TRANSLATE: {
				polygon = QTransform::fromTranslate( -ft.v1, -ft.v2 ).map( polygon );
				if ( ovdTarget == OVDINSIDE || ovdTarget == OVDOUTSIDE ) {
					current = polygon;
				}
				t1 = ft.v1;
				t2 = ft.v2;
				break;
			}
			case FilterTransform::ROTATE: {
				if ( nonSquare )
					polygon = QTransform::fromScale( 1.0 / lastFrame->glSAR, 1.0 ).map( polygon );
				polygon = QTransform().rotateRadians( ft.v1 ).map( polygon );
				angle = ft.v1;
				if ( nonSquare )
					polygon = QTransform::fromScale( lastFrame->glSAR, 1.0 ).map( polygon );
				break;
			}
		}
	}

	QSharedPointer<GLFilter> filter;
	for ( int i = 0; i < frameSample->videoFilters.count(); ++i ) {
		if ( frameSample->videoFilters.at( i )->ovdEnabled() ) {
			filter = frameSample->videoFilters.at( i );
			break;
		}
	}
	
	if ( !filter.isNull() ) {
		if ( !ovdDragging ) {
			ovdDragging = true;
			emit ovdDragStarted( filter );
		}
		if ( ovdTarget == OVDPOINTER ) {
			// where the cursor is in the space of the rectangle of the effect
			QList<OVDUpdateMessage> msg;
			msg.append( OVDUpdateMessage( filter, "pointer", polygon[6] ) );
			emit ovdUpdateSignal( msg );
		}
		else if ( ovdTarget == OVDINSIDE || ovdTarget == OVDOUTSIDE ) {
			current[6] -= current[5];
			QList<OVDUpdateMessage> msg;
			msg.append( OVDUpdateMessage( filter, "translate", QPointF( t1, t2 ) + current[6] ) );
			emit ovdUpdateSignal( msg );
		}
		else if ( stretchable && ((ovdTarget >= OVDTOPLEFT && ovdTarget <= OVDBOTTOMLEFT) || onSide) ) {
			// the opposite side or corner stays where it is, even when rotated
			double ow = current[1].x() - current[0].x();
			double oh = current[2].y() - current[1].y();
			QPointF delta = current[6] - current[5];
			double w = ow, h = oh;
			// which sides move: -1 left or top, 1 right or bottom
			int mx = 0, my = 0;
			switch ( ovdTarget ) {
				case OVDLEFT: mx = -1; break;
				case OVDRIGHT: mx = 1; break;
				case OVDTOP: my = -1; break;
				case OVDBOTTOM: my = 1; break;
				case OVDTOPLEFT: mx = -1; my = -1; break;
				case OVDTOPRIGHT: mx = 1; my = -1; break;
				case OVDBOTTOMRIGHT: mx = 1; my = 1; break;
				case OVDBOTTOMLEFT: mx = -1; my = 1; break;
			}
			if ( mx )
				w = qMax( 1.0, ow + mx * delta.x() );
			if ( my )
				h = qMax( 1.0, oh + my * delta.y() );
			// corners are free, with shift they keep the proportions
			if ( mx && my && keepRatio )
				h = qMax( 1.0, w * oh / ow );

			QPointF shift( s1 * mx * (w - ow) / 2.0, s2 * my * (h - oh) / 2.0 );
			if ( nonSquare )
				shift.rx() *= lastFrame->glSAR;
			shift = QTransform().rotateRadians( -angle ).map( shift );
			if ( nonSquare )
				shift.rx() /= lastFrame->glSAR;

			QList<OVDUpdateMessage> msg;
			msg.append( OVDUpdateMessage( filter, "stretch", QPointF( w, h ) ) );
			msg.append( OVDUpdateMessage( filter, "translate", QPointF( t1, t2 ) + shift ) );
			emit ovdUpdateSignal( msg );
		}
		else if ( ovdTarget >= OVDTOPLEFT && ovdTarget <= OVDZOOMCENTER ) {
			double ow = current[1].x() - current[0].x();
			double oh = current[2].y() - current[1].y();
			double w, h;
			QList<OVDUpdateMessage> msg;
			switch ( ovdTarget ) {
				case OVDZOOMCENTER: {
					w = qMax( 0.0, ow + 2 * (current[6].x() - current[5].x()) );
					msg.append( OVDUpdateMessage( filter, "scale", QPointF( s1 * w * 100.0 / ow, 1.0 ) ) );
					break;
				}
				case OVDBOTTOMRIGHT: {
					w = qMax( 0.0, current[6].x() - current[0].x() );
					h = w * oh / ow;
					msg.append( OVDUpdateMessage( filter, "scale", QPointF( s1 * w * 100.0 / ow, 1.0 ) ) );
					msg.append( OVDUpdateMessage( filter, "translate", QPointF( t1, t2 ) + QPointF( (s1 * (w - ow)) / 2.0, (s2 * (h - oh)) / 2.0 ) ) );
					break;
				}
				case OVDBOTTOMLEFT: {
					w = qMax( 0.0, current[2].x() - current[6].x() );
					h = w * oh / ow;
					msg.append( OVDUpdateMessage( filter, "scale", QPointF( s1 * w * 100.0 / ow, 1.0 ) ) );
					msg.append( OVDUpdateMessage( filter, "translate", QPointF( t1, t2 ) - QPointF( (s1 * (w - ow)) / 2.0, (s2 * (oh - h)) / 2.0 ) ) );
					break;
				}
				case OVDTOPRIGHT: {
					w = qMax( 0.0, current[6].x() - current[0].x() );
					h = w * oh / ow;
					msg.append( OVDUpdateMessage( filter, "scale", QPointF( s1 * w * 100.0 / ow, 1.0 ) ) );
					msg.append( OVDUpdateMessage( filter, "translate", QPointF( t1, t2 ) + QPointF( (s1 * (w - ow)) / 2.0, (s2 * (oh - h)) / 2.0 ) ) );
					break;
				}
				case OVDTOPLEFT: {
					w = qMax( 0.0, current[2].x() - current[6].x() );
					h = w * oh / ow;
					msg.append( OVDUpdateMessage( filter, "scale", QPointF( s1 * w * 100.0 / ow, 1.0 ) ) );
					msg.append( OVDUpdateMessage( filter, "translate", QPointF( t1, t2 ) - QPointF( (s1 * (w - ow)) / 2.0, (s2 * (h - oh)) / 2.0 ) ) );
					break;
				}
			}
			emit ovdUpdateSignal( msg );
		}
	}
}
	


bool VideoWidget::cursorInside( QPointF cursorPos )
{
	if ( ovdPoints.count() < 4 )
		return false;

	double bax = ovdPoints[1].x() - ovdPoints[0].x();
	double bay = ovdPoints[1].y() - ovdPoints[0].y();
	double dax = ovdPoints[3].x() - ovdPoints[0].x();
	double day = ovdPoints[3].y() - ovdPoints[0].y();
	if ( (cursorPos.x() - ovdPoints[0].x() ) * bax + ( cursorPos.y() - ovdPoints[0].y() ) * bay < 0.0 )
		return false;
	if ( (cursorPos.x() - ovdPoints[1].x() ) * bax + ( cursorPos.y() - ovdPoints[1].y() ) * bay > 0.0 )
		return false;
	if ( (cursorPos.x() - ovdPoints[0].x() ) * dax + ( cursorPos.y() - ovdPoints[0].y() ) * day < 0.0 )
		return false;
	if ( (cursorPos.x() - ovdPoints[3].x() ) * dax + ( cursorPos.y() - ovdPoints[3].y() ) * day > 0.0 )
		return false;
	
	return true;
}
