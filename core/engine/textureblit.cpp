#include <epoxy/gl.h>

#include "engine/textureblit.h"

#include <QDebug>



// the four corners come from gl_VertexID, nothing is read from a buffer
static const char *vertexShader =
	"#version 330 core\n"
	"uniform vec4 area;\n"
	"out vec2 tc;\n"
	"void main() {\n"
	"	vec2 uv = vec2( gl_VertexID & 1, gl_VertexID >> 1 );\n"
	"	tc = uv;\n"
	"	gl_Position = vec4( mix( area.xy, area.zw, uv ), 0.0, 1.0 );\n"
	"}\n";

static const char *fragmentShader =
	"#version 330 core\n"
	"uniform sampler2D tex;\n"
	"in vec2 tc;\n"
	"out vec4 color;\n"
	"void main() {\n"
	"	color = texture( tex, tc );\n"
	"}\n";



TextureBlit::TextureBlit() : areaLocation( -1 ), failed( false )
{
}



bool TextureBlit::init()
{
	if ( program )
		return true;
	if ( failed )
		return false;

	QScopedPointer<QOpenGLShaderProgram> p( new QOpenGLShaderProgram );
	if ( !p->addShaderFromSourceCode( QOpenGLShader::Vertex, vertexShader ) ||
	     !p->addShaderFromSourceCode( QOpenGLShader::Fragment, fragmentShader ) ||
	     !p->link() ) {
		qWarning() << "TextureBlit:" << p->log();
		failed = true;
		return false;
	}
	// a core profile draws nothing without a vertex array, even an empty one
	if ( !vao.create() ) {
		qWarning() << "TextureBlit: no vertex array";
		failed = true;
		return false;
	}
	areaLocation = p->uniformLocation( "area" );
	p->bind();
	p->setUniformValue( "tex", 0 );
	p->release();
	program.swap( p );
	return true;
}



bool TextureBlit::draw( unsigned int texture, double x0, double y0, double x1, double y1 )
{
	if ( !init() )
		return false;

	program->bind();
	program->setUniformValue( areaLocation, QVector4D( x0, y0, x1, y1 ) );
	glActiveTexture( GL_TEXTURE0 );
	glBindTexture( GL_TEXTURE_2D, texture );
	vao.bind();
	glDrawArrays( GL_TRIANGLE_STRIP, 0, 4 );
	vao.release();
	// the others, QPainter for one, do not expect ours
	program->release();
	return true;
}
