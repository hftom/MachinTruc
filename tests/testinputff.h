#ifndef TESTINPUTFF_H
#define TESTINPUTFF_H

#include "AutoTest.h"



class TestInputFF : public QObject
{
    Q_OBJECT

private slots:
    void probeReturnsTrue();
	void probeReturnsFalse();
	void streamDurationCorrectlyDetected();
	void allFramesDecoded();
	void seekBackOneFrameFromEnd();
	void seekStart();
	void resampleDoubleFrameRate();
	void resampleTripleFrameRate();
	void resampleHalfFrameRate();
	void pictureFollowsAChangingSpeed_data();
	void pictureFollowsAChangingSpeed();
	void pictureStartsWhereTheClipIsAskedTo();
	void slowPicturesCanBeMixed_data();
	void slowPicturesCanBeMixed();
	void mixedPicturesFollowTheMoment_data();
	void mixedPicturesFollowTheMoment();
	void mixOfTwoPictures();
	void soundFollowsAChangingSpeed_data();
	void soundFollowsAChangingSpeed();
	void readSomeTakesWhatIsThere();
	void memLeakTest();
	void decoderStartsWithNothing();
	void imageOfAnyWidthIsNotSkewed();
	void hugeBufferHasItsOwnChunk();
	void profileGivenWhileRunningIsUsedAtTheNextStart();
	void lastReadOfASoundIsBounded();
	void aFileWhichMovedIsReadBackwardWithoutWaiting();
};

DECLARE_TEST(TestInputFF)

#endif // TESTINPUTFF_H
