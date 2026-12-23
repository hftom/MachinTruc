#include "AutoTest.h"



// the editing of the timeline, with the mouse and the keys
class TestEditing : public QObject
{
	Q_OBJECT
private slots:
	void init();
	void cleanup();
	void deleteLeavesAGap();
	void handleOnThePictureIsUndone();
	void rippleDelete();
	void rippleTrim();
	void shiftDragKeepsTheViewsWhereTheClipsAre();
	void moveAfterTheReleaseMovesNothing();
	void rippleTrimKeepsTransitions();
	void moveAllTracks();
	void moveAllTracksWithTransitions();
	void moveToAnotherTrackAtTheSameTime();
	void rightClickDuringADrag();
	void roll();
	void undoGivesTheSpeedCurveBack();
	void speedCurveChangesTheLengthOfTheClip();
	void aClipOfTheWholeFileTakesAnySpeed();
	void speedCurveDialogFollowsTheMouse();
	void speedCurveEndsWhereTheClipEnds();
	void pointFieldsCanBeTypedIn();
	void speedWindowKeepsTheCurve();
	void mixingThePicturesIsPartOfTheEdit();
	void slip();
	void insert();
	void overwrite();
	void insertRefusedInATransition();
	void playheadComesBackWithUndo();
	void dragSeveralSources();
	void dropATransitionOnATransition();
	void theViewAcceptsADraggedSource();
	void anApplicationDragShowsWhatIsAccepted();
	void anEffectDroppedOnAClipIsFoundUnderThePointer();
	void trackHeight();
	void customEffectWithParametersSurvivesDuplicateAndSplit();
	void aCopyOfATransitionIsNotTheOriginal();
	void aNewFrameRateMovesTheClips();
	void tracksComeAndGoUnderTheLockOfTheScene();
	void splitDuringTheZoomAnimationIsAtThePlayhead();
	void addTransitionOnACut();
	void addTransitionAlreadyAsAskedChangesNothing();
	void addTransitionByOverlap();
	void addTransitionByOverlapOnAllTracks();
	void addTransitionsByOverlapOfASelection();
	void overlapTransitionsOfShortClipsInARow();
	void transitionsOfClipsSelectedByARectangle();
	void settingsOfTheSelectedTransitions();
	void settingsOfTheEffectsOfTheSelectedClips();
	void addTransitionWithoutMuchMedia();
	void addTransitionsOfASelectionOrAtThePlayhead();
	void soundAndPictureCanBeCut();
	void cutSoundAndPictureAreSavedAndCopied();
	void clickOnAClipEndsTheTypingInTheSearchField();
};

DECLARE_TEST(TestEditing)
