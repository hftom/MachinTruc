#ifndef TESTOUTPUTFF_H
#define TESTOUTPUTFF_H

#include "AutoTest.h"



class TestOutputFF : public QObject
{
    Q_OBJECT

private slots:
	void encode();
	void writtenFile();
	void diskFull();
	void onlyEncodersWhichWork();
	void qualityLevels_data();
	void qualityLevels();
	void colorsKeepTheirPlace();
	void encodersAreTriedInOrder();
	void hardwareEncoderFallsBackToSoftware();
	void audioBitRate();
	void choicesAreRemembered();
	void endOfAnExport();
	void endsWhenTheInputEnds();
	void exportOfTheMarkedZone();
	void exportFromThePlayhead();
	void sourcesAreNotWrittenOver();

	void outputNameKeepsWhatIsNotAnExtension();
};

DECLARE_TEST(TestOutputFF)

#endif // TESTOUTPUTFF_H
