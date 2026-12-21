#ifndef GLWORKCONTEXT_H
#define GLWORKCONTEXT_H

#include <QObject>
#include <QSurfaceFormat>

class QOpenGLContext;
class QThread;
class QOffscreenSurface;



// An OpenGL context without window, for a thread of the engine: it makes
// current on an offscreen surface. Created in the thread of the interface
// (the surface needs it), it is then given to a thread with
// context()->moveToThread(), as any context.
class GLWorkContext : public QObject
{
	Q_OBJECT
public:
	// shared: the context whose textures are seen by this one, may be NULL
	GLWorkContext( QOpenGLContext *shared, const QSurfaceFormat &format, QObject *parent = NULL );
	~GLWorkContext();

	// the format of every context of the program: core profile 3.3, which is also what macOS gives.
	// To be set before the QApplication is created.
	static void setDefaultFormat();

	bool isValid() const;
	bool isSharing() const;
	bool makeCurrent();
	void doneCurrent();
	QOpenGLContext *context() const { return glContext; }
	// to the thread which is to use it, not current anywhere
	void moveContextToThread( QThread *thread );

private:
	QOpenGLContext *glContext;
	QOffscreenSurface *surface;
};

#endif // GLWORKCONTEXT_H
