#include "AutoTest.h"

class QOffscreenSurface;
class QOpenGLContext;



// renders the video effects, skipped without OpenGL
class TestEffects : public QObject
{
	Q_OBJECT
private slots:
	void initTestCase();
	void init();
	void everyVideoFilterRenders();
	void everyTransitionRenders();
	void renderingKeepsTheSettings();
	void cropShowsTheWholePictureOnlyWhileEdited();
	void cropHandles();
	void neutralSettingsChangeNothing();
	void chromaKeyRemovesTheScreen();
	void shapeMaskMatchesItsFrame();
	void titlePlaybackEndsOnTheFullTitle();
	void cleanupTestCase();

private:
	QOffscreenSurface *surface;
	QOpenGLContext *context;
	bool ready;
};

DECLARE_TEST(TestEffects)
