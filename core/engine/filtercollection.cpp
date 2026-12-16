#include <QObject>
#include "filtercollection.h"



//FilterCollection FilterCollection::globalInstance = FilterCollection();
FilterCollection* FilterCollection::globalInstance = NULL;



FilterCollection::FilterCollection()
{
	// video filters
	//videoFilters.append( FilterEntry( "lens", "GLTest", tr("Test"), &Maker<GLTest>::make ) );
	videoFilters.append( FilterEntry( "fx/GLSaturation", "GLSaturation", tr("Saturation"), &Maker<GLSaturation>::make ) );
	videoFilters.append( FilterEntry( "fx/GLContrast", "GLContrast", tr("Contrast Brightness"), &Maker<GLContrast>::make ) );
	videoFilters.append( FilterEntry( "fx/GLWhiteBalance", "GLWhiteBalance", tr("White balance"), &Maker<GLWhiteBalance>::make ) );
	videoFilters.append( FilterEntry( "fx/GLLiftGammaGain", "GLLiftGammaGain", tr("Color grading"), &Maker<GLLiftGammaGain>::make ) );
	videoFilters.append( FilterEntry( "fx/GLCurves", "GLCurves", tr("Color curves"), &Maker<GLCurves>::make ) );
	videoFilters.append( FilterEntry( "fx/GLLut", "GLLut", tr("3D LUT"), &Maker<GLLut>::make ) );
	videoFilters.append( FilterEntry( "fx/GLBlur", "GLBlur", tr("Blur"), &Maker<GLBlur>::make ) );
	videoFilters.append( FilterEntry( "fx/GLLensBlur", "GLLensBlur", tr("Lens blur"), &Maker<GLLensBlur>::make ) );
	//videoFilters.append( FilterEntry( "lens", "GLDeconvolutionSharpen", tr("Sharpen (deconvolution)"), &Maker<GLDeconvolutionSharpen>::make ) );
	videoFilters.append( FilterEntry( "fx/GLSharpen", "GLSharpen", tr("Sharpen"), &Maker<GLSharpen>::make ) );
	//videoFilters.append( FilterEntry( "lens", "GLDenoise", tr("Denoise"), &Maker<GLDenoise>::make ) );
	videoFilters.append( FilterEntry( "fx/GLDiffusion", "GLDiffusion", tr("Soften"), &Maker<GLDiffusion>::make ) );
	videoFilters.append( FilterEntry( "fx/GLGlow", "GLGlow", tr("Glow"), &Maker<GLGlow>::make ) );
	videoFilters.append( FilterEntry( "fx/GLMirror", "GLMirror", tr("Mirror"), &Maker<GLMirror>::make ) );
	videoFilters.append( FilterEntry( "fx/GLSize", "GLSize", tr("Size and position"), &Maker<GLSize>::make ) );
	videoFilters.append( FilterEntry( "fx/GLPanZoom", "GLPanZoom", tr("Animated image"), &Maker<GLPanZoom>::make ) );
	videoFilters.append( FilterEntry( "fx/GLDistort", "GLDistort", tr("Distort"), &Maker<GLDistort>::make ) );
	videoFilters.append( FilterEntry( "fx/GLCrop", "GLCrop", tr("Crop"), &Maker<GLCrop>::make ) );
	videoFilters.append( FilterEntry( "fx/GLStabilize", "GLStabilize", tr("Stabilize"), &Maker<GLStabilize>::make ) );
	videoFilters.append( FilterEntry( "fx/GLVignette", "GLVignette", tr("Vignette"), &Maker<GLVignette>::make ) );
	videoFilters.append( FilterEntry( "fx/GLOldFilm", "GLOldFilm", tr("Old film"), &Maker<GLOldFilm>::make ) );
	videoFilters.append( FilterEntry( "fx/GLRainOnGlass", "GLRainOnGlass", tr("Rain on glass"), &Maker<GLRainOnGlass>::make ) );
	videoFilters.append( FilterEntry( "fx/GLSnow", "GLSnow", tr("Snow"), &Maker<GLSnow>::make ) );
	videoFilters.append( FilterEntry( "fx/GLOverlayText", "GLOverlayText", tr("Text"), &Maker<GLOverlayText>::make ) );
	videoFilters.append( FilterEntry( "fx/GLCredits", "GLCredits", tr("Rolling credits"), &Maker<GLCredits>::make ) );
	videoFilters.append( FilterEntry( "fx/GLSubtitles", "GLSubtitles", tr("Subtitles"), &Maker<GLSubtitles>::make ) );
	videoFilters.append( FilterEntry( "fx/GLShape", "GLShape", tr("Shape"), &Maker<GLShape>::make ) );
	videoFilters.append( FilterEntry( "fx/GLVideoText", "GLVideoText", tr("Video text"), &Maker<GLVideoText>::make ) );
	videoFilters.append( FilterEntry( "fx/GLFlames", "GLFlames", tr("Flames"), &Maker<GLFlames>::make ) );
	videoFilters.append( FilterEntry( "fx/GLBorder", "GLBorder", tr("Border color"), &Maker<GLBorder>::make ) );
	videoFilters.append( FilterEntry( "fx/GLBackgroundColor", "GLBackgroundColor", tr("Background color"), &Maker<GLBackgroundColor>::make ) );
	//videoFilters.append( FilterEntry( "draw", "GLEdge", tr("Edge"), &Maker<GLEdge>::make ) );
	videoFilters.append( FilterEntry( "fx/GLHandDrawing", "GLHandDrawing", tr("Hand drawing"), &Maker<GLHandDrawing>::make ) );
	videoFilters.append( FilterEntry( "fx/GLChromaKey", "GLChromaKey", tr("Chroma key"), &Maker<GLChromaKey>::make ) );
	videoFilters.append( FilterEntry( "fx/GLSoftBorder", "GLSoftBorder", tr("Soft border"), &Maker<GLSoftBorder>::make ) );
	videoFilters.append( FilterEntry( "fx/GLOpacity", "GLOpacity", tr("Opacity"), &Maker<GLOpacity>::make ) );
	videoFilters.append( FilterEntry( "fx/GLCut", "GLCut", tr("Erase"), &Maker<GLCut>::make ) );
	videoFilters.append( FilterEntry( "fx/GLFadeIn", "GLFadeIn", tr("Fade in"), &Maker<GLFadeIn>::make ) );
	videoFilters.append( FilterEntry( "fx/GLFadeOut", "GLFadeOut", tr("Fade out"), &Maker<GLFadeOut>::make ) );
	videoFilters.append( FilterEntry( "fx/GLDropShadow", "GLDropShadow", tr("Drop shadow"), &Maker<GLDropShadow>::make ) );
	videoFilters.append( FilterEntry( "fx/GLDefish", "GLDefish", tr("Defish"), &Maker<GLDefish>::make ) );
	videoFilters.append( FilterEntry( "fx/GLPixelize", "GLPixelize", tr("Pixelize"), &Maker<GLPixelize>::make ) );
	videoFilters.append( FilterEntry( "fx/GLWater", "GLWater", tr("Water"), &Maker<GLWater>::make ) );
	videoFilters.append( FilterEntry( "fx/GLKaleidoscope", "GLKaleidoscope", tr("Kaleidoscope"), &Maker<GLKaleidoscope>::make ) );
	videoFilters.append( FilterEntry( "fx/GLCustom", "GLCustom", tr("Custom"), &Maker<GLCustom>::make ) );
	
	// not offered any more, but the projects which use them are still read
	legacyVideoFilters.append( FilterEntry( "fx/GLText", "GLText", tr("Text"), &Maker<GLText>::make ) );

	// source video filters, a subset of videoFilters
	sourceVideoFilters.append( FilterEntry( "colors", "GLSaturation", tr("Saturation"), &Maker<GLSaturation>::make ) );
	sourceVideoFilters.append( FilterEntry( "colors", "GLWhiteBalance", tr("White balance"), &Maker<GLWhiteBalance>::make ) );
	sourceVideoFilters.append( FilterEntry( "colors", "GLLiftGammaGain", tr("Lift Gamma Gain"), &Maker<GLLiftGammaGain>::make ) );
	//sourceVideoFilters.append( FilterEntry( "lens", "GLDeconvolutionSharpen", tr("Sharpen"), &Maker<GLDeconvolutionSharpen>::make ) );
	sourceVideoFilters.append( FilterEntry( "colors", "GLCurves", tr("Color curves"), &Maker<GLCurves>::make ) );
	sourceVideoFilters.append( FilterEntry( "lens", "GLSharpen", tr("Sharpen (fast)"), &Maker<GLSharpen>::make ) );
	sourceVideoFilters.append( FilterEntry( "size", "GLCrop", tr("Crop"), &Maker<GLCrop>::make ) );
	sourceVideoFilters.append( FilterEntry( "size", "GLStabilize", tr("Stabilize"), &Maker<GLStabilize>::make ) );
	sourceVideoFilters.append( FilterEntry( "deform", "GLDefish", tr("Defish"), &Maker<GLDefish>::make ) );
	
	// video transitions
	videoTransitions.append( FilterEntry( "fx/GLMix", "GLMix", tr("Crossfade"), &Maker<GLMix>::make ) );
	videoTransitions.append( FilterEntry( "fx/GLPush", "GLPush", tr("Push"), &Maker<GLPush>::make ) );
	videoTransitions.append( FilterEntry( "fx/GLCover", "GLCover", tr("Cover"), &Maker<GLCover>::make ) );
	videoTransitions.append( FilterEntry( "fx/GLWipe", "GLWipe", tr("Wipe"), &Maker<GLWipe>::make ) );
	videoTransitions.append( FilterEntry( "fx/GLHardCut", "GLHardCut", tr("Hard cut"), &Maker<GLHardCut>::make ) );
	videoTransitions.append( FilterEntry( "fx/GLFadeOutIn", "GLFadeOutIn", tr("Fade out in"), &Maker<GLFadeOutIn>::make ) );
	videoTransitions.append( FilterEntry( "fx/GLFrostedGlass", "GLFrostedGlass", tr("Frosted glass"), &Maker<GLFrostedGlass>::make ) );
	videoTransitions.append( FilterEntry( "fx/GLCrossZoom", "GLCrossZoom", tr("Cross zoom"), &Maker<GLCrossZoom>::make ) );
	videoTransitions.append( FilterEntry( "fx/GLZoomIn", "GLZoomIn", tr("Zoom in"), &Maker<GLZoomIn>::make ) );

	// audio filters
	audioFilters.append( FilterEntry( "fx/AudioFadeIn", "AudioFadeIn", tr("Fade in"), &Maker<AudioFadeIn>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioFadeOut", "AudioFadeOut", tr("Fade out"), &Maker<AudioFadeOut>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioVolume", "AudioVolume", tr("Volume"), &Maker<AudioVolume>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioCompressor", "AudioCompressor", tr("Voice compressor"), &Maker<AudioCompressor>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioEqualizer", "AudioEqualizer", tr("Equalizer"), &Maker<AudioEqualizer>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioNormalize", "AudioNormalize", tr("Normalize loudness"), &Maker<AudioNormalize>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioDenoise", "AudioDenoise", tr("Noise reduction"), &Maker<AudioDenoise>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioDucker", "AudioDucker", tr("Duck under other tracks"), &Maker<AudioDucker>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioGate", "AudioGate", tr("Noise gate"), &Maker<AudioGate>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioPassFilter", "AudioPassFilter", tr("High and low cut"), &Maker<AudioPassFilter>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioHum", "AudioHum", tr("Hum removal"), &Maker<AudioHum>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioDeEsser", "AudioDeEsser", tr("De-esser"), &Maker<AudioDeEsser>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioPeakLimiter", "AudioPeakLimiter", tr("Limiter"), &Maker<AudioPeakLimiter>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioPan", "AudioPan", tr("Balance and width"), &Maker<AudioPan>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioChannels", "AudioChannels", tr("Channels"), &Maker<AudioChannels>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioEcho", "AudioEcho", tr("Echo"), &Maker<AudioEcho>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioReverb", "AudioReverb", tr("Reverb"), &Maker<AudioReverb>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioModulation", "AudioModulation", tr("Chorus and phaser"), &Maker<AudioModulation>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioDistortion", "AudioDistortion", tr("Distortion"), &Maker<AudioDistortion>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioTremolo", "AudioTremolo", tr("Tremolo"), &Maker<AudioTremolo>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioRobot", "AudioRobot", tr("Robot voice"), &Maker<AudioRobot>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioRadio", "AudioRadio", tr("Telephone and radio"), &Maker<AudioRadio>::make ) );
	audioFilters.append( FilterEntry( "fx/AudioPitch", "AudioPitch", tr("Pitch shift"), &Maker<AudioPitch>::make ) );
	
	// source audio filters, a subset of audioFilters
	sourceAudioFilters.append( FilterEntry( "sound", "AudioVolume", tr("Volume"), &Maker<AudioVolume>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioCompressor", tr("Voice compressor"), &Maker<AudioCompressor>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioEqualizer", tr("Equalizer"), &Maker<AudioEqualizer>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioGate", tr("Noise gate"), &Maker<AudioGate>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioPassFilter", tr("High and low cut"), &Maker<AudioPassFilter>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioHum", tr("Hum removal"), &Maker<AudioHum>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioDeEsser", tr("De-esser"), &Maker<AudioDeEsser>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioPeakLimiter", tr("Limiter"), &Maker<AudioPeakLimiter>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioPan", tr("Balance and width"), &Maker<AudioPan>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioChannels", tr("Channels"), &Maker<AudioChannels>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioEcho", tr("Echo"), &Maker<AudioEcho>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioReverb", tr("Reverb"), &Maker<AudioReverb>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioModulation", tr("Chorus and phaser"), &Maker<AudioModulation>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioDistortion", tr("Distortion"), &Maker<AudioDistortion>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioTremolo", tr("Tremolo"), &Maker<AudioTremolo>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioRobot", tr("Robot voice"), &Maker<AudioRobot>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioRadio", tr("Telephone and radio"), &Maker<AudioRadio>::make ) );
	sourceAudioFilters.append( FilterEntry( "sound", "AudioPitch", tr("Pitch shift"), &Maker<AudioPitch>::make ) );
	
	// audio transitions
	audioTransitions.append( FilterEntry( "sound", "AudioCrossFade", tr("Crossfade"), &Maker<AudioCrossFade>::make ) );
	audioTransitions.append( FilterEntry( "sound", "AudioHardCut", tr("Hard cut"), &Maker<AudioHardCut>::make ) );
};



FilterCollection* FilterCollection::getGlobalInstance()
{
	if (!globalInstance) {
		globalInstance = new FilterCollection();
	}
	return globalInstance;
}



QSharedPointer<Filter> FilterCollection::createVideoFilter(QString filterName)
{
	QSharedPointer<Filter> f;
	for ( int i = 0; i < videoFilters.count(); ++i ) {
		if ( videoFilters.at(i).identifier == filterName ) {
			f = videoFilters[i].create();
			break;
		}
	}
	for ( int i = 0; f.isNull() && i < legacyVideoFilters.count(); ++i ) {
		if ( legacyVideoFilters.at(i).identifier == filterName )
			f = legacyVideoFilters[i].create();
	}
	
	return f;
}



QSharedPointer<Filter> FilterCollection::createAudioFilter(QString filterName)
{
	QSharedPointer<Filter> f;
	for ( int i = 0; i < audioFilters.count(); ++i ) {
		if ( audioFilters.at(i).identifier == filterName ) {
			f = audioFilters[i].create();
			break;
		}
	}
	
	return f;
}



QSharedPointer<Filter> FilterCollection::createVideoTransitionFilter(QString filterName)
{
	QSharedPointer<Filter> f;
	for ( int i = 0; i < videoTransitions.count(); ++i ) {
		if ( videoTransitions.at(i).identifier == filterName ) {
			f = videoTransitions[i].create();
			break;
		}
	}
	
	return f;
}



QSharedPointer<Filter> FilterCollection::createAudioTransitionFilter(QString filterName)
{
	QSharedPointer<Filter> f;
	for ( int i = 0; i < audioTransitions.count(); ++i ) {
		if ( audioTransitions.at(i).identifier == filterName ) {
			f = audioTransitions[i].create();
			break;
		}
	}
	
	return f;
}
