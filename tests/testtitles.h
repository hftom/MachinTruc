#include "AutoTest.h"



class TestTitles : public QObject
{
	Q_OBJECT
private slots:
	void everyPresetShowsUp();
	void revealsEndOnTheFullTitle();
	void typewriterCompletesOnTheLastFrame();
	void flyingLettersComeFromTheEdges();
	void decodingShowsOtherLettersFirst();
	void outlineIsDrawnThenFilled();
	void lettersBounceOnTheirPlace();
	void tickerGoesBy();
	void counterCounts();
	void creditsRollInAndOut();
	void creditsOptionsChangeTheRows();
	void creditsOptionsHoldUntilReset();
	void creditsOptionsAlign();
	void creditsOptionsColor();
	void creditsJustifiedParagraph();
	void creditsSliceIsTheSameAsTheWhole();
	void creditsAreNotLimitedInLength();
	void longSubtitleStaysWhileOthersCome();
	void noCaptionDrawsNothing();
};

DECLARE_TEST(TestTitles)
