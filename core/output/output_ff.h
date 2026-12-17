#ifndef OUTPUTFF_H
#define OUTPUTFF_H

#include <QThread>
#include <atomic>
#include <QString>

#include "engine/frame.h"
#include "common_ff.h"



// the choices of an export, besides the codec and the size
struct EncodeSettings
{
	EncodeSettings() : quality( -1 ), speed( 1 ), audioRate( 128 ) {}

	int quality;  // OutputFF::qualityLevel, or -1 for the bit rate
	int speed;  // OutputFF::speedLevel
	int audioRate;  // kb/s
};



class OutputFF : public QThread
{
	Q_OBJECT
public:
	enum videoCodec{VCODEC_HEVC, VCODEC_H264, VCODEC_MPEG2};
	enum qualityLevel{QUALITY_VERYHIGH, QUALITY_HIGH, QUALITY_MEDIUM, QUALITY_LOW};
	enum speedLevel{SPEED_FAST, SPEED_NORMAL, SPEED_SLOW};

	OutputFF( MQueue<Frame*> *vf, MQueue<Frame*> *af );
	~OutputFF();
	
	bool init( QString filename, Profile &prof, int vrate, int vcodec, QString vcodecName, double end,
		const EncodeSettings &settings = EncodeSettings() );
	void startEncode( bool show = true );
	bool cancel();
	// No more picture nor sound will come: what is queued is encoded, whether or
	// not the pictures reached the end asked, and the encoding ends. Called when the
	// playback has come to the end of the timeline, which the pictures alone do not
	// always tell: a picture missing at the end, or less sound than pictures, and the
	// encoder would wait for ever.
	void endOfInput() { inputEnded = true; }
	// whether something went wrong while encoding or writing
	bool failed() const { return error; }
	
private:
	void run();
	void close();
	bool openFormat( QString filename, Profile &prof, int vrate, int vcodec, QString vcodecName );
	bool openVideo( Profile &prof, int vrate, int vcodec, QString vcodecName );
	// one way of opening an encoder: the context is kept if it opens, freed if not
	bool tryVideoCodec( const AVCodec *codec, Profile &prof, int vrate, int vcodec, int attempt );
	void setQualityAndSpeed( const AVCodec *codec, int vcodec, int attempt );
	bool openAudio( Profile &prof, int vcodec );
	bool encodeVideo( Frame *f, int nFrame );
	bool encodeAudio( Frame *f, int nFrame );
	bool sendAudio( int nSamples );
	// encodes the frame, or the end of the stream with NULL, and writes what comes out
	bool writeFrame( AVCodecContext *codecCtx, AVStream *stream, AVFrame *frame );
	
	MQueue<Frame*> *audioFrames;
	MQueue<Frame*> *videoFrames;
	bool running;
	std::atomic<bool> inputEnded;
	bool error;
	EncodeSettings choices;
	
	AVFormatContext *formatCtx;
	
	AVStream *videoStream;
	AVCodecContext *videoCodecCtx;
	AVFrame *videoFrame;
	
	AVStream *audioStream;
	AVCodecContext *audioCodecCtx;
	AVFrame *audioFrame;
	uint8_t *audioSamples;
	int audioSamplesSize;
	uint8_t *audioBuffer;
	int audioBufferLen;
	int totalSamples;
	int audioCodecFrameSize;
	// of the samples given to the encoder
	AVSampleFormat inputSampleFormat;
	int inputChannels;
	SwrContext *swr;

	double endPTS;
	
	bool showFrameProgress;
	
signals:
	void showFrame( Frame* );
};

#endif // OUTPUTFF_H
