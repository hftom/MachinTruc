#ifndef FILTERCOLLECTION_H
#define FILTERCOLLECTION_H

// auto filters
#include "vfx/glpadding.h"
#include "vfx/glresize.h"
#include "vfx/glnormalizesar.h"
#include "vfx/glorientation.h"
#include "vfx/glpanzoom.h"

// video filters
#include "vfx/glbackgroundcolor.h"
#include "vfx/glblur.h"
#include "vfx/gllensblur.h"
#include "vfx/glborder.h"
#include "vfx/glcontrast.h"
#include "vfx/glcrop.h"
#include "vfx/glcustom.h"
#include "vfx/glcut.h"
#include "vfx/gldeconvolutionsharpen.h"
#include "vfx/gldenoise.h"
#include "vfx/gldiffusion.h"
#include "vfx/gldistort.h"
#include "vfx/gldefish.h"
#include "vfx/gldropshadow.h"
#include "vfx/gledge.h"
#include "vfx/glglow.h"
#include "vfx/glhanddrawing.h"
#include "vfx/glkaleidoscope.h"
#include "vfx/glliftgammagain.h"
#include "vfx/glmirror.h"
#include "vfx/glopacity.h"
#include "vfx/glpixelize.h"
#include "vfx/glsaturation.h"
#include "vfx/glsharpen.h"
#include "vfx/glsize.h"
#include "vfx/glsoftborder.h"
#include "vfx/glstabilize.h"
#include "vfx/gltext.h"
#include "vfx/glcredits.h"
#include "vfx/glsubtitles.h"
#include "vfx/glshape.h"
#include "vfx/overlaytext.h"
#include "vfx/glvideotext.h"
#include "vfx/glflames.h"
#include "vfx/gllut.h"
#include "vfx/glcurves.h"
#include "vfx/glchromakey.h"
#include "vfx/glvignette.h"
#include "vfx/gloldfilm.h"
#include "vfx/glrainonglass.h"
#include "vfx/glsnow.h"
#include "vfx/glwater.h"
#include "vfx/glwhitebalance.h"
#include "vfx/gltest.h"

// video compositions
#include "vfx/glmix.h"
#include "vfx/glpush.h"
#include "vfx/glcover.h"
#include "vfx/glwipe.h"
#include "vfx/glcrosszoom.h"
#include "vfx/glfadeoutin.h"
#include "vfx/glfrostedglass.h"
#include "vfx/glhardcut.h"
#include "vfx/gloverlay.h"
#include "vfx/glzoomin.h"

// audio filters
#include "afx/audiovolume.h"
#include "afx/audiocompressor.h"
#include "afx/audioequalizer.h"
#include "afx/audionormalize.h"
#include "afx/audiodenoise.h"
#include "afx/audioducker.h"
#include "afx/audiogate.h"
#include "afx/audiopassfilter.h"
#include "afx/audiohum.h"
#include "afx/audiodeesser.h"
#include "afx/audiopeaklimiter.h"
#include "afx/audiopan.h"
#include "afx/audiochannels.h"
#include "afx/audioecho.h"
#include "afx/audioreverb.h"
#include "afx/audiomodulation.h"
#include "afx/audiodistortion.h"
#include "afx/audiotremolo.h"
#include "afx/audiorobot.h"
#include "afx/audioradio.h"
#include "afx/audiopitch.h"

// audio compositions
#include "afx/audiocopy.h"
#include "afx/audiomix.h"
#include "afx/audiocrossfade.h"
#include "afx/audiohardcut.h"

#include <QCoreApplication>



template <class T>
class Maker
{
public:
	static Filter* make( QString id, QString name ) { return new T( id, name ); }
};



class FilterEntry
{
public:
	FilterEntry( QString ic, QString id, QString n, Filter* (*p)(QString,QString) )
		: identifier( id ),
		name( n ),
		icon( ic ),
		makeFilter( p )
	{}
	
	QSharedPointer<Filter> create() { return QSharedPointer<Filter>( makeFilter( identifier, name ) ); }

	QString identifier; // must be unique
	QString name; // translated UI name
	QString icon;

private:
	Filter* (*makeFilter)(QString,QString);
};



class FilterCollection
{
	Q_DECLARE_TR_FUNCTIONS(FilterCollection)
public:
	static FilterCollection* getGlobalInstance();
	
	QSharedPointer<Filter> createVideoFilter(QString filterName);
	QSharedPointer<Filter> createAudioFilter(QString filterName);
	QSharedPointer<Filter> createVideoTransitionFilter(QString filterName);
	QSharedPointer<Filter> createAudioTransitionFilter(QString filterName);

	QList<FilterEntry> videoFilters;
	// the effects which are not offered any more
	QList<FilterEntry> legacyVideoFilters;
	QList<FilterEntry> sourceVideoFilters;
	QList<FilterEntry> videoTransitions;
	QList<FilterEntry> audioFilters;
	QList<FilterEntry> sourceAudioFilters;
	QList<FilterEntry> audioTransitions;
	
private:
	FilterCollection();
	~FilterCollection() {}
	
	//static FilterCollection globalInstance;
	static FilterCollection *globalInstance;
};

#endif // FILTERCOLLECTION_H
