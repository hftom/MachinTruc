#include "AutoTest.h"



class TestTimeline : public QObject
{
	Q_OBJECT
private slots:
	void firstClipsOfEachTrack();
	void allTracksMoveToTheRight();
	void allTracksStopOnTheClipBefore();
};

DECLARE_TEST(TestTimeline)
