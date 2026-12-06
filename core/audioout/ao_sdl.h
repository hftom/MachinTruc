#ifndef AUDIOOUTSDL_H
#define AUDIOOUTSDL_H

#include <QByteArray>
#include <QMutex>

#include <sys/time.h>

#include <SDL2/SDL_audio.h>

#include "engine/playbackbuffer.h"
#include "audioout/audiometer.h"

typedef void (*READDATACALLBACK) ( Frame **data, double time, void *userdata );



class AudioOutSDL
{
public:
	AudioOutSDL();
	~AudioOutSDL();
	void setPlaybackBuffer( PlaybackBuffer *pb );
	void setReadCallback( void *func, void *userdata );

	void go();
	void stop();
	// plays a short piece of sound, while nothing else is playing: it takes the
	// place of what is left of the previous one
	void scrub( const uint8_t *data, int bytes, bool floats, int channels );
	void setScrubEnabled( bool b );
	AudioMeter* getMeter() { return &meter; }

private:
	static void streamRequestCallback( void *userdata, uint8_t *stream, int len );
	void clearScrub();

	uint8_t *buffer;
	int bufferSize, bufferLen, bufferOffset;
	int bytesPerSample, sampleRate;

	READDATACALLBACK readData;
	void *readUserData;
	
	PlaybackBuffer *playbackBuffer;
	AudioMeter meter;
	
	QMutex mutex;
	bool running;

	QByteArray scrubData;
	int scrubOffset;
	bool scrubEnabled;
};
#endif //AUDIOOUTSDL_H
