#ifndef AUDIOANALYSIS_H
#define AUDIOANALYSIS_H

#include <vector>

#include <QHash>
#include <QMutex>
#include <QSet>
#include <QSharedPointer>
#include <QString>
#include <QThreadPool>

#include "audioout/audiometer.h"
#include "afx/spectrum.h"



// What has been measured on a whole file.
class AnalysisData
{
public:
	AnalysisData() : valid( false ), fileSize( 0 ), fileTime( 0 ), firstPts( 0 ) {}

	// Integrated loudness (LUFS) and sample peak (dBFS) of a part of the file,
	// times in microseconds. Returns false if there is only silence there.
	bool measure( double start, double duration, double &loudness, double &peak ) const;

	bool save( const QString &cacheFile, const QString &path ) const;
	bool load( const QString &cacheFile, const QString &path );

	bool valid;
	qint64 fileSize, fileTime;  // to detect that the file has changed
	double firstPts;            // time of the first block
	std::vector<float> blocks;  // K weighted mean square of 100 ms blocks
	std::vector<float> peaks;   // sample peak of the same blocks
	std::vector<float> noise;   // noise power per frequency bin, may be empty

	// Waveform, one value every 10 ms: square root of the amplitude, so that
	// quiet sounds keep some precision, scaled to 255.
	std::vector<quint8> wavePeak, waveRms;
	static double waveDuration() { return 10000.0; }  // microseconds
};



// Accumulates measures over 48 kHz stereo interleaved samples.
class AudioMeasure
{
public:
	AudioMeasure();
	void process( const float *data, int samples );
	void finish( AnalysisData &data );

private:
	void spectrumFrame();

	KWeighting weighting[2];
	double blockSum;
	float blockPeak;
	int blockSamples;
	std::vector<float> blocks, peaks;

	void closeWaveWindow();
	std::vector<quint8> wavePeak, waveRms;
	float windowPeak;
	double windowSum;
	int windowSamples;

	float input[2][Spectrum::SIZE];
	int filled;
	std::vector<float> smoothed;
	int smoothCount;
	std::vector<quint32> histogram;
};



// Analyses of whole files, done once in the background and kept on disk,
// so that all projects share them. Thread safe.
class AudioAnalysisCache
{
public:
	static AudioAnalysisCache* instance();

	// Returns a null pointer while the file is being analyzed, and starts
	// the analysis if needed. An invalid result means there is no sound.
	QSharedPointer<const AnalysisData> get( const QString &path );

	// for tests, the default is ~/MachinTruc/audio
	void setDirectory( const QString &dir ) { directory = dir; }
	QString cacheFile( const QString &path ) const;

	static QSharedPointer<AnalysisData> analyze( const QString &path );

private:
	AudioAnalysisCache();
	void run( const QString &path );
	friend class AudioAnalysisTask;

	QMutex mutex;
	QHash< QString, QSharedPointer<AnalysisData> > results;
	QSet<QString> pending;
	QThreadPool pool;
	QString directory;
};

#endif // AUDIOANALYSIS_H
