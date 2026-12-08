#include "AutoTest.h"



class TestAudio : public QObject
{
	Q_OBJECT
private slots:
	void limiterKeepsQuietSoundUntouched();
	void limiterKeepsTheCeiling();
	void compressorFollowsItsCurve();
	void compressorStreamsAreIndependent();
	void compressorForgetsAfterSeek();
	void equalizerFlatIsTransparent();
	void equalizerGains();
	void duckerLowersUnderVoice();
	void crossfadeLaws();
	void analysisMeasuresLoudness();
	void normalizeReachesTheTarget();
	void denoiseLowersTheNoise();
};

DECLARE_TEST(TestAudio)
