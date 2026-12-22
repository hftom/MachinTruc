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
	void headerNumbersMustBeNumbers();
	void trackNumbersAreChecked();
	void clipsWhichCannotBePlacedAreRefused();
	void speedCurveIsSavedAndReadBack();
	void timelinesShowingThemselvesAreBroken();
	void duplicateTimelineIdsAreMadeDifferent();
	void customShaderIsKeptByTheProject();
	void profileDialogKeepsAPixelShapeWhichLoads();
	void profileDialogKeepsWhatNoPresetHas();
	void sourcePropertiesKeepWhatTheFileSays();
};

DECLARE_TEST(TestProject)
