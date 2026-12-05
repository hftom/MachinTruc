#include "AutoTest.h"



class TestProject : public QObject
{
	Q_OBJECT
private slots:
	void everyFilterIsSavedAndReadBack();
	void animationIsSavedAndReadBack();
	void disabledEffectIsSavedAndReadBack();
	void unknownAndMissingParameters();
	void oldShapeAndSelectionColor();
	void unknownFilterIsReported();
};

DECLARE_TEST(TestProject)
