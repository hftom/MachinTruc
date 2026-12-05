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
	void jumpsStopAtTheZone();
};

DECLARE_TEST(TestTimeline)
