#include "AutoTest.h"



// Opens the main window as the application does, never showing it. Skipped
// without OpenGL.
class TestApplication : public QObject
{
	Q_OBJECT
private slots:
	void opensTheMainWindow();
	void loadsTheTranslations();
};

DECLARE_TEST(TestApplication)
