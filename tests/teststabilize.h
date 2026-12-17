#include "AutoTest.h"



// the analysis of the motion of the camera, and its smoothing
class TestStabilize : public QObject
{
	Q_OBJECT
private slots:
	void smoothingKeepsWhatIsSlow();
	void zoomHidesTheBorders();
	void defaultSmoothingIsTheFormerOne();
	void rawMotionIsSavedAndRead();
	void damagedFilesAreNotTrusted();
	void analysisOfAVideo();
	void settingIsAppliedWhileShowing();
	void waitingAnalysisKeepsItsSource();
};

DECLARE_TEST(TestStabilize)
