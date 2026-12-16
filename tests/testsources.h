#include "AutoTest.h"



// the sources, their preview, and the project they belong to
class TestSources : public QObject
{
	Q_OBJECT
private slots:
	void init();
	void cleanup();
	void inAndOutPoints();
	void zoneOfTheTimeline();
	void rulerOfTheTimeline();
	void playheadAndActiveTrack();
	void overviewOfTheTimeline();
	void followingThePlayhead();
	void zoomWithTheWheel();
	void activeTrackStays();
	void dragFromThePlayer();
	void clickTheSourceToSeeItAgain();
	void patternsAndPresetsAreShownInThePlayer();
	void outPointAtTheFrameRateOfTheSource();
	void properties();
	void unsavedChanges();
	void titleOnlyProject();
	void presetsAreInTheListAndMakeClips();
	void effectsOfAClipAreSavedAsAPreset();
	void recentProjects();
	void fileMenuHasQuit();
	void compoundEffectsAreDroppedOnAClip();
	void compoundEffectsKeepTheirBase();
	void reopenOptionIsRemembered();
	void searchAndSortTheMedias();
	void clickOutsideTheSearchFieldEndsTheTyping();
	void monitorSwitchShowsWhatIsShown();
	void playerShowsTheTimelineAfterDropAndClick();
	void projectSettingsWaitForTheEndOfTheDrag();
};

DECLARE_TEST(TestSources)
