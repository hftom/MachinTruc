#include "engine/glworkcontext.h"

#include <QOpenGLContext>
#include <QOffscreenSurface>



GLWorkContext::GLWorkContext( QOpenGLContext *shared, const QSurfaceFormat &format, QObject *parent )
	: QObject( parent ),
	glContext( new QOpenGLContext() ),
	surface( new QOffscreenSurface() )
{
	surface->setFormat( format );
	surface->create();
	glContext->setFormat( format );
	if ( shared )
		glContext->setShareContext( shared );
	glContext->create();
}



void GLWorkContext::setDefaultFormat()
{
	QSurfaceFormat format;
	format.setVersion( 3, 3 );
	format.setProfile( QSurfaceFormat::CoreProfile );
	QSurfaceFormat::setDefaultFormat( format );
}



GLWorkContext::~GLWorkContext()
{
	delete glContext;
	// the surface goes with the thread of the interface
	surface->deleteLater();
}



bool GLWorkContext::isValid() const
{
	return glContext->isValid() && surface->isValid();
}



bool GLWorkContext::isSharing() const
{
	return glContext->shareContext() != NULL;
}



bool GLWorkContext::makeCurrent()
{
	return glContext->makeCurrent( surface );
}



void GLWorkContext::doneCurrent()
{
	glContext->doneCurrent();
}



void GLWorkContext::moveContextToThread( QThread *thread )
{
	glContext->moveToThread( thread );
}
