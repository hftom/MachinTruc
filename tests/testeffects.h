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
	void everyDemonstrationShowsSomething();
	void oldFilm();
	void rainOnGlass();
	void snow();
	void everySoundDemonstrationHasItsFiles();
	void wipeStartsAndEndsOnThePictures();
	void resizeIsThereForAPictureTallerThanTheProject();
	void zoomTransitionWithoutItsEffectsDoesNothing();
	void customParameterWithAReservedNameIsLeftOut();
	void customParametersOutliveTheTextOfTheShader();
	void textWithoutTextRenders();
	void textBoxShapes();
	void textPointer();
	void textFrameWithoutText();
	void textOldSettingsRenderTheSame();
	void textAnimations();
	void crossZoomStartsAndEndsOnThePictures();
	void fadeGoesToTheColor();
	void transitionCurve();
	void everyTransitionRenders();
	void transitionIcons();
	void everyEntryHasItsPicture();
	void renderingKeepsTheSettings();
	void creditsScrollThroughTheirSlices();
	void handDrawingOfALargePicture();
	void handDrawingSettings();
	void customShadersHaveTheirOwnDescriptor();
	void cropShowsTheWholePictureOnlyWhileEdited();
	void cropHandles();
	void lensBlurIsMadeSmallWhenLarge();
	void lensBlur();
	void stabilizeKeepsTheDetail();
	void stabilizeFollowsAPictureMadeFromTwo();
	void neutralSettingsChangeNothing();
	void chromaKeyLeavesOutTheShrinkBlurWhenItIsNotNeeded();
	void chromaKeyRemovesTheScreen();
	void chromaKeyDarkSubjectNoise();
	void shapeMaskMatchesItsFrame();
	void titlePlaybackEndsOnTheFullTitle();
	void shapesAreDrawn();
	void shapeFillBorderShadowAndTurn();
	void bubblePointerJoinsTheBody();
	void shapeBubble();
	void shapeWipesAndMasks();
	void shapeAnimations();
	void shapeHandles();
	void shapeKeepsItsSettingsInTheProject();
	void overlayTextIsDrawn();
	void overlayTextBox();
	void overlayTextLines();
	void overlayTextReveals();
	void overlayTextScrollsAndCounts();
	void overlayTextAnimations();
	void overlayTextBubbleAndTimecode();
	void legacyTextBecomesTheNewOne();
	void projectsWithTheOldTextAreRead();
	void projectsWithTheOldTitleEffectAreRead();
	void creditsAndSubtitlesAreEffectsOfTheirOwn();
	void overlayTextHandles();
	void overlayTextKeepsItsSettingsInTheProject();
	void cleanupTestCase();

private:
	QOffscreenSurface *surface;
	QOpenGLContext *context;
	bool ready;
};

DECLARE_TEST(TestEffects)
