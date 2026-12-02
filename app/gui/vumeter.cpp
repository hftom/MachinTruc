#include <QPainter>

#include "vumeter.h"

#define FLOORDB -60.0f
#define FALLPERSECOND 24.0f
#define HOLDMS 1500
// the limiter keeps the mix at -0.3 dBFS
#define LIMITDB -0.35f



VuMeter::VuMeter( AudioMeter *m, QWidget *parent ) : QWidget( parent ),
	meter( m ),
	momentary( AudioMeter::silence() ),
	shortTerm( AudioMeter::silence() ),
	serial( 0 )
{
	for ( int i = 0; i < 2; ++i ) {
		level[i] = hold[i] = AudioMeter::silence();
		holdTime[i] = 0;
	}
	setFixedWidth( 64 );
	setMinimumHeight( 90 );
	setToolTip( tr("Peak level (dBFS) and loudness (LUFS)\nM: momentary, S: short-term\nLIM: the limiter is reducing the level") );

	clock.start();
	connect( &timer, SIGNAL(timeout()), this, SLOT(refresh()) );
	timer.start( 40 );
}



void VuMeter::refresh()
{
	AudioMeter::Levels l = meter->read();
	bool fresh = l.serial != serial;
	if ( fresh ) {
		serial = l.serial;
		idle.restart();
		momentary = l.momentary;
		shortTerm = l.shortTerm;
	}
	// nothing played for a while
	else if ( idle.isValid() && idle.elapsed() > 500 ) {
		momentary = shortTerm = AudioMeter::silence();
	}

	qint64 now = clock.elapsed();
	float fall = FALLPERSECOND * timer.interval() / 1000.0f;
	for ( int i = 0; i < 2; ++i ) {
		float p = fresh ? l.peak[i] : AudioMeter::silence();
		level[i] = qMax( p, level[i] - fall );
		if ( p >= hold[i] || now - holdTime[i] > HOLDMS ) {
			hold[i] = p >= hold[i] ? p : level[i];
			holdTime[i] = now;
		}
		if ( p >= LIMITDB )
			limited.restart();
	}

	update();
}



int VuMeter::toY( float db, const QRect &r ) const
{
	float v = qBound( 0.0f, (db - FLOORDB) / -FLOORDB, 1.0f );
	return r.bottom() + 1 - qRound( v * r.height() );
}



void VuMeter::paintEvent( QPaintEvent* )
{
	QPainter p( this );
	p.fillRect( rect(), QColor( 30, 30, 30 ) );
	QFont f = font();
	f.setPixelSize( 10 );
	p.setFont( f );
	int line = 13;

	// limiter indicator
	bool lim = limited.isValid() && limited.elapsed() < HOLDMS;
	QRect top( 0, 0, width(), line );
	p.setPen( lim ? QColor( 255, 80, 80 ) : QColor( 90, 90, 90 ) );
	p.drawText( top, Qt::AlignCenter, "LIM" );

	QRect area( 0, line + 4, width(), height() - 3 * line - 10 );
	if ( area.height() > 10 ) {
		for ( int i = 0; i < 2; ++i ) {
			QRect bar( 4 + i * 12, area.top(), 10, area.height() );
			p.fillRect( bar, QColor( 55, 55, 55 ) );
			// green up to -18, yellow up to -6, then red
			const float limits[] = { FLOORDB, -18.0f, -6.0f, 0.0f };
			const QColor colors[] = { QColor( 60, 190, 80 ), QColor( 225, 200, 50 ), QColor( 230, 70, 60 ) };
			for ( int z = 0; z < 3; ++z ) {
				float to = qMin( level[i], limits[z + 1] );
				if ( to > limits[z] )
					p.fillRect( QRect( bar.left(), toY( to, area ), bar.width(), toY( limits[z], area ) - toY( to, area ) ), colors[z] );
			}
			if ( hold[i] > FLOORDB )
				p.fillRect( bar.left(), qMin( toY( hold[i], area ), area.bottom() - 1 ), bar.width(), 2, Qt::white );
		}

		// scale
		p.setPen( QColor( 170, 170, 170 ) );
		const int marks[] = { 0, -6, -12, -18, -24, -36, -48 };
		int last = -100;
		for ( int i = 0; i < 7; ++i ) {
			int y = toY( marks[i], area );
			if ( y - last < 11 )
				continue;
			last = y;
			p.drawLine( 29, y, 32, y );
			p.drawText( QRect( 34, y - 6, width() - 34, 12 ), Qt::AlignLeft | Qt::AlignVCenter, QString::number( marks[i] ) );
		}
	}

	p.setPen( QColor( 220, 220, 220 ) );
	const float values[] = { momentary, shortTerm };
	const char *names[] = { "M", "S" };
	for ( int i = 0; i < 2; ++i ) {
		QRect r( 4, height() - (2 - i) * line - 2, width() - 8, line );
		p.drawText( r, Qt::AlignLeft | Qt::AlignVCenter, names[i] );
		QString s = values[i] < -70.0f ? "--" : QString::number( values[i], 'f', 1 );
		p.drawText( r, Qt::AlignRight | Qt::AlignVCenter, s );
	}
}
