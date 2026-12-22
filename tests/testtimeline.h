#include "AutoTest.h"



class TestTimeline : public QObject
{
	Q_OBJECT
private slots:
	void firstClipsOfEachTrack();
	void allTracksMoveToTheRight();
	void allTracksStopOnTheClipBefore();
	void rippleDeleteClosesTheGap();
	void rippleDeleteKeepsTransitions();
	void rippleTrim();
	void rippleTrimLimits();
	void rollMovesTheCut();
	void slipShowsAnotherPart();
	void speedScalesWhatTheFileGives();
	void splitKeepsTheSpeed();
	void jumpsStopAtTheZone();
	void playersReadTheSameSceneApart();
	void editsTellEveryPlayer();
	void aFarChangeDoesNotCancelANearOne();
	void removedClipsReleaseTheirInput();
};

DECLARE_TEST(TestTimeline)
