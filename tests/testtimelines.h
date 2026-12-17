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
	void openedOverAnotherProject();
	void aProjectWithMissingFilesIsMarkedChanged();
	void exportsTheShownOne();
	void severalClipsOfATrackAreCopiedToAnother();
	void clipsOfSeveralTracksAreCopiedToAnother();
	void refusedPasteIsSaid();
	void aTimelineIsAClipOfAnother();
	void aTimelineIsNotLongerThanItIs();
	void aTimelineIsNotUsedInsideItself();
	void aTimelineUsedElsewhereIsNotDeleted();
	void historyOfAnotherTimelineDoesNotKeepADeletedOne();
	void nestedTimelinesAreSavedAndReadBack();
};

DECLARE_TEST(TestTimelines)
