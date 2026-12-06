#include "AutoTest.h"



// the several timelines of a project
class TestTimelines : public QObject
{
	Q_OBJECT
private slots:
	void init();
	void cleanup();
	void newTimelineIsEmptyAndShown();
	void eachTimelineKeepsItsClips();
	void undoStaysInItsTimeline();
	void duplicateIsIndependent();
	void deleteTheShownOne();
	void savedAndReadBack();
	void exportsTheShownOne();
	void severalClipsOfATrackAreCopiedToAnother();
	void clipsOfSeveralTracksAreCopiedToAnother();
	void refusedPasteIsSaid();
};

DECLARE_TEST(TestTimelines)
