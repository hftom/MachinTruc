#include <unistd.h>

#include <SDL2/SDL.h>

#include "audioout/ao_sdl.h"



AudioOutSDL::AudioOutSDL()
	: bufferSize( 1024 ),
	bufferLen( 0 ),
	bufferOffset( 0 ),
	readData( NULL ),
	readUserData( NULL ),
	running( false ),
	scrubOffset( 0 ),
	scrubEnabled( true )
{
	buffer = (uint8_t*)malloc( bufferSize );
	Profile p;

	// SDL would catch SIGINT and SIGTERM and turn them into events that nobody reads
	SDL_SetHint( SDL_HINT_NO_SIGNAL_HANDLERS, "1" );
	SDL_Init( SDL_INIT_AUDIO );

	SDL_AudioSpec ss, obt;
	ss.freq = sampleRate = DEFAULTSAMPLERATE;
	ss.format = DEFAULTSAMPLEFORMAT == Profile::SAMPLE_FMT_32F ? AUDIO_F32SYS : AUDIO_S16SYS;
	ss.channels = DEFAULTCHANNELS;
	bytesPerSample = ss.channels * Profile::bytesPerChannel(&p);
	ss.silence = 0;
	ss.samples = bufferSize;
	ss.callback = streamRequestCallback;
	ss.userdata = this;

	SDL_OpenAudio( &ss, &obt );
	
	printf("SDL audio obtained : freq=%d format=%d channels=%d\n", obt.freq, obt.format, obt.channels);
}



AudioOutSDL::~AudioOutSDL()
{
	SDL_Quit();
}


void AudioOutSDL::setPlaybackBuffer( PlaybackBuffer *pb )
{
	playbackBuffer = pb;
}



void AudioOutSDL::go()
{
	meter.reset();
	mutex.lock();
	clearScrub();
	mutex.unlock();
	// The device may be running already (it keeps playing silence after the playhead was moved) and SDL_PauseAudio takes the lock
	// of the device, which the callback holds all the time it waits for sound. So `running` must not be set before: a callback
	// which begins in between would wait for sound that nobody asks for until this call returns, which it never does.
	SDL_PauseAudio( 0 );
	mutex.lock();
	running = true;
	mutex.unlock();
}



void AudioOutSDL::stop()
{
	mutex.lock();
	running = false;
	mutex.unlock();

	SDL_PauseAudio( 1 );
	
	mutex.lock();
	bufferLen = bufferOffset = 0;
	clearScrub();
	mutex.unlock();
}



void AudioOutSDL::clearScrub()
{
	scrubData.clear();
	scrubOffset = 0;
}



void AudioOutSDL::setScrubEnabled( bool b )
{
	QMutexLocker ml( &mutex );
	scrubEnabled = b;
	if ( !b )
		clearScrub();
}



// Short fades at both ends, or each piece would start and end with a click.
template <class T> static void fadeEnds( T *data, int samples, int channels )
{
	// 2 ms
	int fade = qMin( DEFAULTSAMPLERATE / 500, samples / 2 );
	for ( int i = 0; i < fade; ++i ) {
		float gain = (float)i / fade;
		for ( int c = 0; c < channels; ++c ) {
			data[i * channels + c] *= gain;
			data[(samples - 1 - i) * channels + c] *= gain;
		}
	}
}



void AudioOutSDL::scrub( const uint8_t *data, int bytes, bool floats, int channels )
{
	{
		QMutexLocker ml( &mutex );
		if ( running || !scrubEnabled || bytes <= 0 || channels <= 0 )
			return;
		scrubData = QByteArray( (const char*)data, bytes );
		scrubOffset = 0;
		if ( floats )
			fadeEnds( (float*)scrubData.data(), bytes / (channels * (int)sizeof(float)), channels );
		else
			fadeEnds( (int16_t*)scrubData.data(), bytes / (channels * (int)sizeof(int16_t)), channels );
	}
	// not with the mutex held: the callback takes it while holding the device.
	// The device then keeps playing silence until the next play or stop.
	SDL_PauseAudio( 0 );
}



void AudioOutSDL::setReadCallback( void *func, void *userdata )
{
	readData = (READDATACALLBACK)func;
	readUserData = userdata;
}



void AudioOutSDL::streamRequestCallback( void *userdata, uint8_t *stream, int len )
{
	Frame *data = NULL;
	AudioOutSDL *ao = (AudioOutSDL*)userdata;

	if ( !ao->readData ) {
		return;
	}
	{
		// not playing: only the piece of sound asked while the playhead moves
		QMutexLocker ml( &ao->mutex );
		if ( !ao->running ) {
			int n = qMin( len, ao->scrubData.size() - ao->scrubOffset );
			memcpy( stream, ao->scrubData.constData() + ao->scrubOffset, n );
			memset( stream + n, 0, len - n );
			ao->scrubOffset += n;
			return;
		}
	}
	struct timeval tv;
	gettimeofday( &tv, NULL );
	double latency = MICROSECOND * ( (double)len / (double)ao->bytesPerSample ) / (double)ao->sampleRate;

	uint8_t *dst = stream;
	int size = len;
	
	ao->mutex.lock();
	// first, copy the remaining samples from previous Frame
	if ( ao->bufferLen ) {
		if ( ao->bufferLen >= size ) {
			memcpy( dst, ao->buffer + ao->bufferOffset, size );
			ao->bufferOffset += size;
			ao->bufferLen -= size;
			if ( !ao->bufferLen )
				ao->bufferOffset = 0;
			ao->mutex.unlock();
			return;
		}
		else {
			memcpy( dst, ao->buffer + ao->bufferOffset, ao->bufferLen );
			dst += ao->bufferLen;
			size -= ao->bufferLen;
			latency += MICROSECOND * ( (double)ao->bufferLen / (double)ao->bytesPerSample ) / (double)ao->sampleRate;
			ao->bufferOffset = 	ao->bufferLen = 0;
		}
	}
	ao->mutex.unlock();

	while ( size ) {
		ao->mutex.lock();
		if ( !ao->running ) {
			memset(dst, 0, size);
			ao->mutex.unlock();
			return;
		}
		ao->readData( &data, (tv.tv_sec * MICROSECOND) + tv.tv_usec + latency, ao->readUserData );
		if ( data ) {
			if ( data->profile.getAudioFormat() == Profile::SAMPLE_FMT_32F )
				ao->meter.process( (float*)data->data(), data->audioSamples(), data->profile.getAudioChannels(), data->profile.getAudioSampleRate() );
			int s = Profile::bytesPerChannel( &data->profile ) * data->profile.getAudioChannels() * data->audioSamples();
			latency += MICROSECOND * ( (double)s / (double)ao->bytesPerSample ) / (double)ao->sampleRate;
			if ( size < s ) {
				memcpy( dst, data->data(), size );
				s -= size;
				// buffer the remaining samples
				if ( ao->bufferSize < s ) {
					ao->bufferSize = s;
					ao->buffer = (uint8_t*)realloc( ao->buffer, ao->bufferSize );
					if ( !ao->buffer )
						qDebug() << "FATAL! Realloc failed. Expect a crash very soon.";
				}
				memcpy( ao->buffer, data->data() + size, s );
				ao->bufferLen += s;
				size = 0;
			}
			else {
				memcpy( dst, data->data(), s );
				dst += s;
				size -= s;
			}
			ao->playbackBuffer->releasedAudioFrame( data );
			data = NULL;
			ao->mutex.unlock();
		}
		else {
			ao->mutex.unlock();
			usleep( 1000 );
			latency += 1000;
		}
	}
}

