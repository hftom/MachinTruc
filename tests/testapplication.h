#include "AutoTest.h"

class TopWindow;



// Opens the main window as the application does, never showing it. Skipped
// without OpenGL.
class TestApplication : public QObject
{
	Q_OBJECT
private slots:
	void initTestCase();
	void init();
	void opensTheMainWindow();
	void savesAndReopensAProject();
	void deletesAndUndoes();
	void loadsTheTranslations();

private:
	TopWindow *window;
	bool ready;
};

DECLARE_TEST(TestApplication)
