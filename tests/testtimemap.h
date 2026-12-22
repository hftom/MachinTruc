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
};

DECLARE_TEST(TestTimeMap)
