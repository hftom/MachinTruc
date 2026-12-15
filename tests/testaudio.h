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
	void gateLowersWhatIsUnderTheThreshold();
	void passFilterCuts();
	void humIsRemoved();
	void deEsserLowersOnlyTheHighs();
	void panAndChannels();
	void echoRepeats();
	void reverbHasATail();
	void modulationEffects();
	void distortionTypes();
	void tremoloRobotAndRadio();
	void pitchIsShifted();
	void peakLimiterKeepsTheCeiling();
	void everyEffectHandlesEveryLayout();
};

DECLARE_TEST(TestAudio)
