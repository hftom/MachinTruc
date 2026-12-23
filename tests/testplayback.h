#include "AutoTest.h"



// The engine playing, with its threads and OpenGL, without any window.
// Skipped without OpenGL.
class TestPlayback : public QObject
{
	Q_OBJECT
private slots:
	void goesOnWithTheNextFrame_data();
	void goesOnWithTheNextFrame();
	void stepsOneFrame();
	void playsFromWhereItWasJustSent();
	void timelineKeepsItsPlayhead_data();
	void timelineKeepsItsPlayhead();
	void checkerboardBehindADemonstration();
	void blurredBackgroundKeepsTheShapes();
	void exportedPictureIsUpright();
	void slowClipIsMixedInTheExport();
	void demonstrationPlaysAgain();
	void anotherTimelineShowsAlone();
	void updateRightAfterSwitchingKeepsThePosition();
	void timelineInsideAnotherShowsAsItsPictures();
	void soundOfATimelineInsideAnother();
	void mutedPictureIsNotShown();
	void mutedSoundIsNotHeard();
	void playDoesNotWaitForSoundWhileTheDeviceIsHeld();
	void movingThePlayheadIsHeard();
	void theLastPositionAskedWins();
	void latePicturesToldTooLateAreNotCounted();
	void playingAskedIsPlaying();
	void everyPatternDraws_data();
	void everyPatternDraws();
	void engineReadsTheTracksWithoutDetachingThem();
	void thumbnailsOfSourcesAreMadeOnce();
	void steppingBackInANestedTimeline();
	void nestedTimelinePreparesItsInputs();
	void soundIsFinishedWhenThePicturesEnd();
	void redrawnPictureHasTheProfileOfTheProject();
	void pictureDrawnAgainWhilePausedIsTheOneShown();
};

DECLARE_TEST(TestPlayback)
