#include "AutoTest.h"



// the effect graph, the status bar and the handles on the video
class TestInterface : public QObject
{
	Q_OBJECT
private slots:
	void init();
	void cleanup();
	void copyAndPasteSeveralEffects();
	void deleteSeveralEffects();
	void deleteKeyForTheEffects();
	void effectsCanBeDisabled();
	void effectsTakeTheRoomOfTheirOwnName();
	void doubleClickAddsAnEffect();
	void demonstrationInThePlayer();
	void statusBarOverTheTimeline();
	void statusBarElsewhere();
	void cropHandlesOnTheVideo();
	void viewOfThePlayerIsZoomed();
	void shapeHandlesOnTheVideo();
	void animationEditorIsDrawn();
	void animationEditorSelectsWithARectangle();
	void scopesAreStackedWhenChecked();
	void optionsAreSavedAsTheyChange();
	void spectrumReadsASine();
	void meterKeepsTheLastSamples();
	void spectrumIsInTheScopePanel();
	void wheelDoesNotChangeTheSettingsOfAnEffect();
	void colorTakenOnTheVideoSeesThePictureWithoutTheEffect();
	void transitionLibraryIsOnTheTransitionsPage();
	void transitionDialogShowsTheTransitionWhichIsThere();
	void newKeyKeepsTheMarksOnTheirKeys();
	void keyBetweenCloseKeysDoesNotBreakTheOrder();
	void deletingTheKeyWhichIsHeldEndsTheDrag();
	void vuMeterLightsStayOnUntilClicked();
	void vuMeterColorsCanBeChosen();
};

DECLARE_TEST(TestInterface)
