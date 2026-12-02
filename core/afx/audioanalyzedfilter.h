#ifndef AUDIOANALYZEDFILTER_H
#define AUDIOANALYZEDFILTER_H

#include "afx/audiofilter.h"
#include "engine/audioanalysis.h"



// A filter needing measures made on the whole file. The sampler tells it which
// part of which file it is applied to, nothing is stored in projects.
class AudioAnalyzedFilter : public AudioFilter
{
public:
	AudioAnalyzedFilter( QString id, QString name )
		: AudioFilter( id, name ), ready( false ), loudness( 0 ), start( 0 ), duration( 0 ) {}

	// times in microseconds, called from the composer thread
	void setClip( const QString &path, double from, double length ) {
		if ( data && path == file && from == start && length == duration )
			return;
		file = path;
		start = from;
		duration = length;
		data = AudioAnalysisCache::instance()->get( path );
		double peak;
		ready = data && data->measure( from, length, loudness, peak );
	}

protected:
	QSharedPointer<const AnalysisData> data;
	bool ready;        // false until analyzed, or if there is only silence
	double loudness;   // of the part used

private:
	QString file;
	double start, duration;
};

#endif //AUDIOANALYZEDFILTER_H
