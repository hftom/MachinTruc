#include "AutoTest.h"



class TestTimeMap : public QObject
{
	Q_OBJECT
private slots:
	void constantSpeedIsAMultiplication();
	void rampIsTheIntegralOfTheSpeed();
	void timeOfSpanIsTheOtherWay();
	void beyondTheKeysTheSpeedStays();
	void takingOffTheHeadKeepsTheRest();
	void keysAreKeptSane();
	void soundOfAConstantSpeed();
	void soundFollowsARamp();
	void soundOfAClipGoingBackward();
	void soundEndsWithTheFile();
	void soundIsTheSameWhateverComesInChunks();
	void soundOf16Bits();
};

DECLARE_TEST(TestTimeMap)
