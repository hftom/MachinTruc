#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>

#include "vumeter.h"

#define FLOORDB -60.0f
#define FALLPERSECOND 24.0f
#define HOLDMS 1500
// the mark of the peak falls slower than the bar
#define HOLDFALLPERSECOND 14.0f
// a frame at 60 Hz
#define REFRESHMS 16
// height of a lit segment and of the dark line under it
#define SEGMENT 3
#define SEGMENTGAP 1
// the limiter keeps the mix at -0.3 dBFS
#define LIMITDB -0.35f



VuMeter::VuMeter( AudioMeter *m, QWidget *parent ) : QWidget( parent ),
	meter( m ),
	lastTick( 0 ),
	momentary( AudioMeter::silence() ),
	shortTerm( AudioMeter::silence() ),
	serial( 0 ),
	colors( ICEFIRE )
{
	for ( int i = 0; i < 2; ++i ) {
		level[i] = hold[i] = AudioMeter::silence();
		holdTime[i] = 0;
		clipped[i] = false;
	}
	setFixedWidth( 64 );
	setMinimumHeight( 110 );
	setToolTip( tr("Peak level (dBFS) and loudness (LUFS)\nM: momentary, S: short-term\nLIM: the limiter is reducing the level\nThe red light above a bar: the peaks have reached the limit. Click to clear it.") );

	clock.start();
	connect( &timer, SIGNAL(timeout()), this, SLOT(refresh()) );
	timer.start( REFRESHMS );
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

	// what the bars fall by is the time which went by, not the one the timer asked for
	qint64 now = clock.elapsed();
	float seconds = qBound( 0.001f, (now - lastTick) / 1000.0f, 0.25f);
	lastTick = now;
	for ( int i = 0; i < 2; ++i ) {
		float p = fresh ? l.peak[i] : AudioMeter::silence();
		level[i] = qMax( p, level[i] - FALLPERSECOND * seconds );
		if ( p >= hold[i] ) {
			hold[i] = p;
			holdTime[i] = now;
		}
		// after a while the mark goes down too, never under the bar
		else if ( now - holdTime[i] > HOLDMS )
			hold[i] = qMax( level[i], hold[i] - HOLDFALLPERSECOND * seconds );
		if ( p >= LIMITDB ) {
			limited.restart();
			clipped[i] = true;
		}
	}

	// nothing moved (silence): the window is not to be painted 60 times a second
	QList<float> state;
	state << level[0] << level[1] << hold[0] << hold[1] << momentary << shortTerm << clipped[0] << clipped[1]
		<< (limited.isValid() && limited.elapsed() < HOLDMS);
	if ( state != lastState ) {
		lastState = state;
		update();
	}
}



void VuMeter::setPalette( int p )
{
	colors = qBound( 0, p, int( PALETTES ) - 1 );
	update();
}



void VuMeter::mousePressEvent( QMouseEvent *event )
{
	clipped[0] = clipped[1] = false;
	limited = QElapsedTimer();
	update();
	QWidget::mousePressEvent( event );
}



// the room of the bars: under the limiter text and the lights, above the names of the bars
QRect VuMeter::barArea() const
{
	const int line = 13;
	int top = line + 12;
	return QRect( 0, top, width(), height() - top - 11 - 2 * line - 6 );
}



int VuMeter::toY( float db, const QRect &r ) const
{
	float v = qBound( 0.0f, (db - FLOORDB) / -FLOORDB, 1.0f );
	return r.bottom() + 1 - qRound( v * r.height() );
}



// ICEFIRE: cold at the bottom, turquoise then icy white around the usual levels, then warm
// orange and red where the signal gets close to the limit.
// NATURAL: green, then yellow, orange and red.
// AMBER: copper, orange and yellow like the old meters, cream near the limit, then red.
QColor VuMeter::colorAt( float db ) const
{
	struct Stop { float db; int r, g, b; };
	static const Stop ice[] = {
		{ FLOORDB, 40, 110, 190 }, { -24.0f, 70, 190, 220 }, { -12.0f, 235, 240, 245 },
		{ -5.0f, 255, 190, 60 }, { 0.0f, 255, 70, 40 }
	};
	static const Stop natural[] = {
		{ FLOORDB, 40, 170, 90 }, { -20.0f, 70, 205, 85 }, { -10.0f, 225, 210, 55 },
		{ -4.0f, 240, 145, 45 }, { 0.0f, 235, 60, 55 }
	};
	static const Stop amber[] = {
		{ FLOORDB, 120, 70, 10 }, { -24.0f, 215, 130, 20 }, { -12.0f, 255, 185, 50 },
		{ -4.0f, 255, 225, 140 }, { 0.0f, 255, 90, 60 }
	};
	const Stop *stops = colors == NATURAL ? natural : (colors == AMBER ? amber : ice);
	const int n = 5;
	if ( db <= stops[0].db )
		return QColor( stops[0].r, stops[0].g, stops[0].b );
	for ( int i = 1; i < n; ++i ) {
		if ( db <= stops[i].db ) {
			float t = (db - stops[i - 1].db) / (stops[i].db - stops[i - 1].db);
			return QColor( qRound( stops[i - 1].r + t * (stops[i].r - stops[i - 1].r) ),
				qRound( stops[i - 1].g + t * (stops[i].g - stops[i - 1].g) ),
				qRound( stops[i - 1].b + t * (stops[i].b - stops[i - 1].b) ) );
		}
	}
	return QColor( stops[n - 1].r, stops[n - 1].g, stops[n - 1].b );
}



void VuMeter::paintEvent( QPaintEvent* )
{
	QPainter p( this );
	QLinearGradient back( 0, 0, 0, height() );
	back.setColorAt( 0, QColor( 40, 40, 44 ) );
	back.setColorAt( 1, QColor( 24, 24, 27 ) );
	p.fillRect( rect(), back );
	QFont f = font();
	f.setPixelSize( 10 );
	p.setFont( f );
	const int line = 13;

	// limiter indicator
	bool lim = limited.isValid() && limited.elapsed() < HOLDMS;
	QRect top( 0, 0, width(), line );
	p.setPen( lim ? QColor( 255, 80, 80 ) : QColor( 90, 90, 90 ) );
	p.drawText( top, Qt::AlignCenter, "LIM" );

	QRect area = barArea();
	const int barWidth = 12, barGap = 3, barLeft = 5;
	if ( area.height() > 10 ) {
		// the bars sit in a recess
		QRect frame( barLeft - 3, area.top() - 3, 2 * barWidth + barGap + 6, area.height() + 6 );
		p.fillRect( frame, QColor( 12, 12, 14 ) );
		p.setPen( QColor( 0, 0, 0 ) );
		p.drawLine( frame.topLeft(), frame.topRight() );
		p.drawLine( frame.topLeft(), frame.bottomLeft() );
		p.setPen( QColor( 78, 78, 84 ) );
		p.drawLine( frame.bottomLeft(), frame.bottomRight() );
		p.drawLine( frame.topRight(), frame.bottomRight() );

		const int pitch = SEGMENT + SEGMENTGAP;
		int segments = area.height() / pitch;
		// the room which is left is shared, so that the scale and the segments agree
		float dbPerSegment = -FLOORDB / segments;
		for ( int i = 0; i < 2; ++i ) {
			QRect bar( barLeft + i * (barWidth + barGap), area.top(), barWidth, area.height() );
			// the light of the limit
			QRect light( bar.left(), bar.top() - 10, bar.width(), 5 );
			p.fillRect( light, clipped[i] ? QColor( 255, 60, 50 ) : QColor( 70, 24, 24 ) );
			if ( clipped[i] )
				p.fillRect( light.adjusted( -1, -1, 1, 1 ), QColor( 255, 60, 50, 70 ) );

			int lit = -1;
			for ( int s = 0; s < segments; ++s ) {
				float low = FLOORDB + s * dbPerSegment;
				// from the bottom of the bar
				int y = bar.bottom() + 1 - (s + 1) * pitch + SEGMENTGAP;
				QColor c = colorAt( low + dbPerSegment / 2 );
				bool on = level[i] >= low + dbPerSegment / 2;
				if ( on )
					lit = s;
				// the ones which are off are the same colors, dark
				p.fillRect( QRect( bar.left(), y, bar.width(), SEGMENT ), on ? c : QColor( c.red() / 7 + 10, c.green() / 7 + 10, c.blue() / 7 + 10 ) );
			}
			// a halo around the last lit segments
			for ( int s = qMax( 0, lit - 1 ); s <= lit; ++s ) {
				float low = FLOORDB + s * dbPerSegment;
				QColor c = colorAt( low + dbPerSegment / 2 );
				c.setAlpha( s == lit ? 80 : 40 );
				int y = bar.bottom() + 1 - (s + 1) * pitch + SEGMENTGAP;
				p.fillRect( QRect( bar.left() - 1, y - 1, bar.width() + 2, SEGMENT + 2 ), c );
			}
			// the mark of the highest peak
			if ( hold[i] > FLOORDB ) {
				int s = qBound( 0, int( (hold[i] - FLOORDB) / dbPerSegment ), segments - 1 );
				int y = bar.bottom() + 1 - (s + 1) * pitch + SEGMENTGAP;
				p.fillRect( QRect( bar.left(), y, bar.width(), SEGMENT ), QColor( 255, 255, 255, 230 ) );
			}
			p.setPen( QColor( 150, 150, 150 ) );
			p.drawText( QRect( bar.left() - 2, area.bottom() + 5, bar.width() + 4, 11 ), Qt::AlignCenter, i ? "R" : "L" );
		}

		// scale, the lines go through the bars
		const int marks[] = { 0, -6, -12, -18, -24, -36, -48 };
		int last = -100;
		for ( int i = 0; i < 7; ++i ) {
			int y = toY( marks[i], area );
			if ( y - last < 11 )
				continue;
			last = y;
			p.setPen( QColor( 255, 255, 255, 45 ) );
			p.drawLine( barLeft, y, barLeft + 2 * barWidth + barGap - 1, y );
			p.setPen( QColor( 170, 170, 170 ) );
			p.drawLine( frame.right() + 1, y, frame.right() + 4, y );
			p.drawText( QRect( frame.right() + 6, y - 6, width() - frame.right() - 6, 12 ), Qt::AlignLeft | Qt::AlignVCenter, QString::number( marks[i] ) );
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
