#ifndef TEXTUREBLIT_H
#define TEXTUREBLIT_H

#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QScopedPointer>



// Draws a texture over a rectangle of the framebuffer which is bound, with a
// shader and a vertex array (the core profile has no fixed pipeline). Nothing
// is created before the first draw(), and what it creates belongs to the
// context which is current then: use a given object in one context only, and
// delete it with that context current.
class TextureBlit
{
public:
	TextureBlit();

	// the corner of the texture (0, 0) goes to (x0, y0), the one (1, 1) to (x1, y1),
	// in the coordinates of the framebuffer, from -1 to 1. y0 > y1 turns the picture upside down.
	// Needs GL 3.3.
	bool draw( unsigned int texture, double x0, double y0, double x1, double y1 );

private:
	bool init();

	QScopedPointer<QOpenGLShaderProgram> program;
	QOpenGLVertexArrayObject vao;
	int areaLocation;
	bool failed;
};

#endif // TEXTUREBLIT_H
