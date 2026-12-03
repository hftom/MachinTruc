extern "C" {
	#include <libavcodec/avcodec.h>
	#include <libavformat/avformat.h>
	#include <libswresample/swresample.h>
	#include <libavutil/channel_layout.h>
}

#include <math.h>

#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRunnable>
#include <QSaveFile>

#include "engine/util.h"
#include "audioanalysis.h"

#define CACHE_MAGIC 0x4d544141
#define CACHE_VERSION 2
// 10 ms
#define WAVEWINDOW 480
#define BLOCKDURATION 100000.0

#define RATE 48000
// noise histogram: half decibel steps
#define HMIN -150.0
#define HSTEP 0.5
#define HSIZE 440
// number of frames averaged before looking for the quietest ones
#define SMOOTH 8
#define PERCENTILE 0.1
// ratio of the mean noise power to this percentile, measured on white noise
#define NOISEBIAS 1.8



bool AnalysisData::measure( double start, double duration, double &loudness, double &peak ) const
{
	if ( !valid || blocks.empty() )
		return false;
	int count = blocks.size();
	int first = qBound( 0, (int)((start - firstPts) / BLOCKDURATION + 0.5), count - 1 );
	int last = qBound( first + 1, (int)((start + duration - firstPts) / BLOCKDURATION + 0.5), count );

	// gated integrated loudness over 400 ms blocks overlapping by 75 %
	std::vector<double> gated;
	for ( int i = first + 3; i < last; ++i )
		gated.push_back( ((double)blocks[i] + blocks[i - 1] + blocks[i - 2] + blocks[i - 3]) / 4.0 );
	// shorter than a gating block
	if ( gated.empty() ) {
		double sum = 0;
		for ( int i = first; i < last; ++i )
			sum += blocks[i];
		gated.push_back( sum / (last - first) );
	}

	// absolute gate at -70 LUFS, then relative gate 10 LU below
	double threshold = pow( 10.0, (-70.0 + 0.691) / 10.0 );
	double mean = 0;
	for ( int pass = 0; pass < 2; ++pass ) {
		double sum = 0;
		int n = 0;
		for ( size_t i = 0; i < gated.size(); ++i ) {
			if ( gated[i] > threshold ) {
				sum += gated[i];
				++n;
			}
		}
		if ( !n )
			return false;
		mean = sum / n;
		threshold = qMax( threshold, mean / 10.0 );
	}
	loudness = -0.691 + 10.0 * log10( mean );

	float max = 0;
	for ( int i = first; i < last; ++i )
		max = qMax( max, peaks[i] );
	peak = 20.0 * log10( max + 1e-9 );
	return true;
}



static void writeFloats( QDataStream &out, const std::vector<float> &v )
{
	out << (quint32)v.size();
	out.writeRawData( (const char*)v.data(), v.size() * sizeof(float) );
}



static bool readFloats( QDataStream &in, std::vector<float> &v )
{
	quint32 n;
	in >> n;
	// 100 hours
	if ( in.status() != QDataStream::Ok || n > 3600000 )
		return false;
	v.resize( n );
	return in.readRawData( (char*)v.data(), n * sizeof(float) ) == (int)(n * sizeof(float));
}



static void writeBytes( QDataStream &out, const std::vector<quint8> &v )
{
	out << (quint32)v.size();
	out.writeRawData( (const char*)v.data(), v.size() );
}



static bool readBytes( QDataStream &in, std::vector<quint8> &v )
{
	quint32 n;
	in >> n;
	// 100 hours
	if ( in.status() != QDataStream::Ok || n > 36000000 )
		return false;
	v.resize( n );
	return in.readRawData( (char*)v.data(), n ) == (int)n;
}



bool AnalysisData::save( const QString &cacheFile, const QString &path ) const
{
	QSaveFile file( cacheFile );
	if ( !file.open( QIODevice::WriteOnly ) )
		return false;
	QDataStream out( &file );
	out.setVersion( QDataStream::Qt_5_0 );
	out << (quint32)CACHE_MAGIC << (quint32)CACHE_VERSION << path << fileSize << fileTime << firstPts;
	writeFloats( out, blocks );
	writeFloats( out, peaks );
	writeFloats( out, noise );
	writeBytes( out, wavePeak );
	writeBytes( out, waveRms );
	return file.commit();
}



bool AnalysisData::load( const QString &cacheFile, const QString &path )
{
	QFile file( cacheFile );
	if ( !file.open( QIODevice::ReadOnly ) )
		return false;
	QDataStream in( &file );
	in.setVersion( QDataStream::Qt_5_0 );
	quint32 magic, version;
	QString source;
	qint64 size, time;
	in >> magic >> version >> source >> size >> time >> firstPts;
	QFileInfo info( path );
	if ( magic != CACHE_MAGIC || version != CACHE_VERSION || source != path
		|| size != info.size() || time != info.lastModified().toMSecsSinceEpoch() )
		return false;
	fileSize = size;
	fileTime = time;
	valid = readFloats( in, blocks ) && readFloats( in, peaks ) && readFloats( in, noise )
		&& !blocks.empty() && blocks.size() == peaks.size()
		&& (noise.empty() || noise.size() == Spectrum::BINS)
		&& readBytes( in, wavePeak ) && readBytes( in, waveRms ) && wavePeak.size() == waveRms.size();
	return valid;
}



AudioMeasure::AudioMeasure()
	: blockSum( 0 ),
	blockPeak( 0 ),
	blockSamples( 0 ),
	windowPeak( 0 ),
	windowSum( 0 ),
	windowSamples( 0 ),
	filled( 0 ),
	smoothed( Spectrum::BINS, 0 ),
	smoothCount( 0 ),
	histogram( Spectrum::BINS * HSIZE, 0 )
{
	memset( input, 0, sizeof( input ) );
}



void AudioMeasure::process( const float *data, int samples )
{
	for ( int i = 0; i < samples; ++i ) {
		for ( int j = 0; j < 2; ++j ) {
			float x = data[i * 2 + j];
			blockPeak = qMax( blockPeak, fabsf( x ) );
			windowPeak = qMax( windowPeak, fabsf( x ) );
			windowSum += x * x;
			double v = weighting[j].process( x );
			blockSum += v * v;
			input[j][filled] = x;
		}
		if ( ++windowSamples == WAVEWINDOW )
			closeWaveWindow();
		if ( ++blockSamples == RATE / 10 ) {
			blocks.push_back( blockSum / blockSamples );
			peaks.push_back( blockPeak );
			blockSum = 0;
			blockPeak = 0;
			blockSamples = 0;
		}
		if ( ++filled == Spectrum::SIZE ) {
			spectrumFrame();
			// half overlap
			for ( int j = 0; j < 2; ++j )
				memmove( input[j], input[j] + Spectrum::SIZE / 2, Spectrum::SIZE / 2 * sizeof(float) );
			filled = Spectrum::SIZE / 2;
		}
	}
}

static quint8 waveValue( double amplitude )
{
	return qMin( 255.0, sqrt( amplitude ) * 255.0 + 0.5 );
}



void AudioMeasure::closeWaveWindow()
{
	wavePeak.push_back( waveValue( windowPeak ) );
	waveRms.push_back( waveValue( sqrt( windowSum / (2 * windowSamples) ) ) );
	windowPeak = 0;
	windowSum = 0;
	windowSamples = 0;
}



void AudioMeasure::spectrumFrame()
{
	Spectrum::Complex x[Spectrum::SIZE];
	std::vector<float> power( Spectrum::BINS, 0 );
	double total = 0;
	for ( int j = 0; j < 2; ++j ) {
		for ( int i = 0; i < Spectrum::SIZE; ++i ) {
			x[i] = input[j][i] * Spectrum::window( i );
			total += input[j][i] * input[j][i];
		}
		Spectrum::fft( x, false );
		for ( int k = 0; k < Spectrum::BINS; ++k )
			power[k] += std::norm( x[k] ) / 2.0f;
	}
	// digital silence tells nothing about the noise
	if ( total / (2 * Spectrum::SIZE) < 1e-9 )
		return;

	for ( int k = 0; k < Spectrum::BINS; ++k )
		smoothed[k] += power[k] / SMOOTH;
	if ( ++smoothCount < SMOOTH )
		return;

	for ( int k = 0; k < Spectrum::BINS; ++k ) {
		double db = 10.0 * log10( smoothed[k] + 1e-20 );
		int h = qBound( 0, (int)((db - HMIN) / HSTEP), HSIZE - 1 );
		++histogram[k * HSIZE + h];
		smoothed[k] = 0;
	}
	smoothCount = 0;
}



void AudioMeasure::finish( AnalysisData &data )
{
	if ( windowSamples )
		closeWaveWindow();
	data.wavePeak.swap( wavePeak );
	data.waveRms.swap( waveRms );
	data.blocks.swap( blocks );
	data.peaks.swap( peaks );
	data.valid = !data.blocks.empty();

	// the noise is what remains in the quietest moments of each frequency
	quint64 count = 0;
	for ( int h = 0; h < HSIZE; ++h )
		count += histogram[h];
	if ( count >= 4 ) {
		data.noise.resize( Spectrum::BINS );
		for ( int k = 0; k < Spectrum::BINS; ++k ) {
			quint64 sum = 0;
			int h = 0;
			while ( h < HSIZE - 1 && (sum += histogram[k * HSIZE + h]) < count * PERCENTILE )
				++h;
			data.noise[k] = pow( 10.0, (HMIN + (h + 0.5) * HSTEP) / 10.0 ) * NOISEBIAS;
		}
	}

}



QSharedPointer<AnalysisData> AudioAnalysisCache::analyze( const QString &fileName )
{
	QSharedPointer<AnalysisData> result( new AnalysisData() );
	QFileInfo info( fileName );
	result->fileSize = info.size();
	result->fileTime = info.lastModified().toMSecsSinceEpoch();
	AVFormatContext *format = NULL;
	if ( avformat_open_input( &format, QFile::encodeName( fileName ).constData(), NULL, NULL ) < 0 )
		return result;

	AVCodecContext *codec = NULL;
	SwrContext *swr = NULL;
	AVPacket *packet = av_packet_alloc();
	AVFrame *frame = av_frame_alloc();
	const AVCodec *decoder = NULL;
	int stream = -1;

	if ( avformat_find_stream_info( format, NULL ) >= 0 )
		stream = av_find_best_stream( format, AVMEDIA_TYPE_AUDIO, -1, -1, &decoder, 0 );
	if ( stream >= 0 && decoder ) {
		codec = avcodec_alloc_context3( decoder );
		if ( avcodec_parameters_to_context( codec, format->streams[stream]->codecpar ) < 0
			|| avcodec_open2( codec, decoder, NULL ) < 0 )
			avcodec_free_context( &codec );
	}

	if ( codec ) {
		AudioMeasure measure;
		AVRational base = format->streams[stream]->time_base;
		bool first = true;

		AVChannelLayout stereo;
		av_channel_layout_default( &stereo, 2 );
		std::vector<float> buffer;
		bool finished = false, flushing = false;

		while ( !finished ) {
			if ( !flushing ) {
				if ( av_read_frame( format, packet ) < 0 ) {
					flushing = true;
					avcodec_send_packet( codec, NULL );
				}
				else {
					if ( packet->stream_index == stream )
						avcodec_send_packet( codec, packet );
					av_packet_unref( packet );
				}
			}

			int ret;
			while ( !finished && (ret = avcodec_receive_frame( codec, frame )) >= 0 ) {
				if ( !swr ) {
					if ( swr_alloc_set_opts2( &swr, &stereo, AV_SAMPLE_FMT_FLT, RATE,
							&frame->ch_layout, (AVSampleFormat)frame->format, frame->sample_rate, 0, NULL ) < 0
						|| swr_init( swr ) < 0 ) {
						finished = true;
						break;
					}
				}
				int max = swr_get_out_samples( swr, frame->nb_samples );
				buffer.resize( qMax( max, 1 ) * 2 );
				uint8_t *out = (uint8_t*)buffer.data();
				int n = swr_convert( swr, &out, max, (const uint8_t**)frame->extended_data, frame->nb_samples );

				if ( first ) {
					first = false;
					if ( frame->best_effort_timestamp != AV_NOPTS_VALUE )
						result->firstPts = frame->best_effort_timestamp * av_q2d( base ) * 1000000.0;
				}
				if ( n > 0 )
					measure.process( buffer.data(), n );
				av_frame_unref( frame );
			}
			if ( flushing )
				finished = true;
		}
		measure.finish( *result );
	}

	swr_free( &swr );
	av_frame_free( &frame );
	av_packet_free( &packet );
	avcodec_free_context( &codec );
	avformat_close_input( &format );
	return result;
}



AudioAnalysisCache::AudioAnalysisCache()
{
	pool.setMaxThreadCount( 2 );
	directory = QDir::home().filePath( QString( MACHINTRUC_DIR ) + "/audio" );
}



AudioAnalysisCache* AudioAnalysisCache::instance()
{
	// never destroyed: a running analysis must not delay or crash the exit
	static AudioAnalysisCache *cache = new AudioAnalysisCache();
	return cache;
}



QString AudioAnalysisCache::cacheFile( const QString &path ) const
{
	QByteArray hash = QCryptographicHash::hash( path.toUtf8(), QCryptographicHash::Md5 );
	return directory + "/" + QString( hash.toHex() ) + ".audio";
}



class AudioAnalysisTask : public QRunnable
{
public:
	AudioAnalysisTask( const QString &p ) : path( p ) {}
	void run() { AudioAnalysisCache::instance()->run( path ); }

private:
	QString path;
};



QSharedPointer<const AnalysisData> AudioAnalysisCache::get( const QString &path )
{
	QMutexLocker ml( &mutex );
	if ( pending.contains( path ) )
		return QSharedPointer<const AnalysisData>();

	QFileInfo info( path );
	QSharedPointer<AnalysisData> data = results.value( path );
	if ( data && data->fileSize == info.size() && data->fileTime == info.lastModified().toMSecsSinceEpoch() )
		return data;

	data = QSharedPointer<AnalysisData>( new AnalysisData() );
	if ( data->load( cacheFile( path ), path ) ) {
		results.insert( path, data );
		return data;
	}

	pending.insert( path );
	pool.start( new AudioAnalysisTask( path ) );
	return QSharedPointer<const AnalysisData>();
}



void AudioAnalysisCache::run( const QString &path )
{
	QSharedPointer<AnalysisData> data = analyze( path );
	if ( data->valid ) {
		QDir().mkpath( directory );
		if ( !data->save( cacheFile( path ), path ) )
			qDebug() << "Can't write the audio analysis of" << path;
	}

	QMutexLocker ml( &mutex );
	results.insert( path, data );
	pending.remove( path );
}
