#ifndef EFFECTDEMO_H
#define EFFECTDEMO_H

#include <functional>

#include <QList>
#include <QObject>
#include <QSharedPointer>
#include <QString>

#include "afx/audiofilter.h"
#include "vfx/glfilter.h"

class Sampler;

// the picture the demonstrations are made on, generated with Gemini
#define DEMOPICTURE ":/images/demo/photo.jpg"
// what is looped: the picture alone, then with the effect
#define DEMOLENGTH (5 * MICROSECOND)
#define DEMOBEFORE (1 * MICROSECOND)



// The effects showing what this one does on the picture, with settings making it
// clear; empty if a still picture shows nothing of it. Their positions are
// from the start of a clip of DEMOLENGTH.
QList< QSharedPointer<GLFilter> > demoFilters( const QString &identifier );
// For those without: the picture darkened with this message over it, still.
QList< QSharedPointer<GLFilter> > noDemoFilters( const QString &message );

// The demonstration of an audio effect: a sentence said twice, without it and
// then with it.
struct SoundDemo
{
	// names of the files, music empty but for the effects on another sound
	QString voice, music;
	// of one of the two parts
	double part;
	// on the voice, or on the music if there is one
	QList< QSharedPointer<AudioFilter> > filters;
};
bool soundDemo( const QString &identifier, SoundDemo &demo );
// what is written over the picture meanwhile
QList< QSharedPointer<GLFilter> > soundDemoTexts( const QString &without, const QString &with, double part );

// the file of this name among the demonstration ones, copied where it can be read
QString demoFile( const QString &name );

// Plays the demonstration again each time its end is shown.
class DemoLoop : public QObject
{
public:
	DemoLoop( Sampler *s, QObject *parent = 0 );
	// not while paused, nor once over
	void setRunning( bool b ) { running = b; }
	bool isRunning() const { return running; }
	void setLength( double l ) { length = l; }
	// the position of each picture shown
	void shown( double pts );
	// called after each new start
	std::function<void()> restarted;

private:
	void restart();

	Sampler *sampler;
	bool running, pending;
	double length;
};

#endif // EFFECTDEMO_H
