#include "AutoTest.h"



class TestTitles : public QObject
{
	Q_OBJECT
private slots:
	void everyPresetShowsUp();
	void revealsEndOnTheFullTitle();
	void typewriterCompletesOnTheLastFrame();
	void creditsRollInAndOut();
	void noCaptionDrawsNothing();
};

DECLARE_TEST(TestTitles)
