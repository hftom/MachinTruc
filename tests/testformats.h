#include "AutoTest.h"



class TestFormats : public QObject
{
	Q_OBJECT
private slots:
	void curvesIdentityByDefault();
	void curvesStringRoundTrip();
	void curvesNeverOvershoot();
	void builtinLutsLoad();
	void cubeFileLoads();
	void cubeFileRejected();
	void subtitlesParsed();
	void subtitlesEncodings();
	void animationInterpolation();
	void animationEndsOnTheLastFrame();
	void animationSplitKeepsTheValues();
	void animationRemapOnDoubleRate();
	void animationRemapMergesKeys();
	void videoRotationFromMetadata();
	void sourceInOutPoints();
	void sourceOverrides();
	void overridesReachTheFrames();
};

DECLARE_TEST(TestFormats)
