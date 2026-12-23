#include "AutoTest.h"



class TestFlow : public QObject
{
	Q_OBJECT
private slots:
	void aPairKeepsBothPictures();
	void whatMovesGoesThroughTheMiddle();
	void aPictureWithoutMotionIsAMix();
	void theWeightPicksTheEnds();
	void bigMotionsAreFound_data();
	void bigMotionsAreFound();
	void whatMovesDoesNotDragTheBackground();
};

DECLARE_TEST(TestFlow)
