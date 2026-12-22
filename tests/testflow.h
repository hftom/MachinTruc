#include "AutoTest.h"



class TestFlow : public QObject
{
	Q_OBJECT
private slots:
	void aPairKeepsBothPictures();
	void whatMovesGoesThroughTheMiddle();
	void aPictureWithoutMotionIsAMix();
	void theWeightPicksTheEnds();
};

DECLARE_TEST(TestFlow)
