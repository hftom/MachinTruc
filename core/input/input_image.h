// kate: tab-indent on; indent-width 4; mixedindent off; indent-mode cstyle; remove-trailing-space on;

#ifndef INPUTIMAGE_H
#define INPUTIMAGE_H

#include <QImage>
#include <QSemaphore>

#include "input/input.h"



class InputImage : public InputBase
{
	Q_OBJECT
public:
	InputImage();
	~InputImage();
	bool open( QString fn );
	// takes the pixels of a picture of 24 or 32 bits
	void setImage( const QImage &image );
	void openSeekPlay( QString fn, double p, bool backward = false );
	void close() {}
	void flush() {}
	void seekFast( float percent );
	void seekNext() {}
	double seekTo( double p );
	void play( bool ) {}
	Frame *getVideoFrame();
	Frame *getAudioFrame( int ) { return NULL; }

	bool probe( QString fn, Profile *prof );

protected:
	void run();

private:
	void getOrientation();
	bool upload( Frame *f );

	int orientation;
	double fps;
	double currentVideoPTS;

	Buffer *buffer;
	int width, height;
	bool rgba;
	QSemaphore *semaphore;
};

#endif //INPUTIMAGE_H
