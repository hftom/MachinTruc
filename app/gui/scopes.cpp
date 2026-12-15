#include <math.h>

#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <QVector>

#include "audioout/audiometer.h"
#include "videoout/videowidget.h"

#include "scopes.h"

#define VECTORSIZE 256



ScopeView::ScopeView( QWidget *parent ) : QWidget( parent ),
	type( HISTOGRAM ),
	clippedLow( 0 ),
	clippedHigh( 0 )
{
	setMinimumSize( 256, 140 );
}



void ScopeView::setImage( const QImage &img )
{
	source = img;
	analyze();
}



void ScopeView::setType( int t )
{
	type = t;
	analyze();
}



QPointF ScopeView::chroma( int r, int g, int b )
{
	double y = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0;
	return QPointF( (b / 255.0 - y) / 1.8556, (r / 255.0 - y) / 1.5748 );
}



static inline int luma( QRgb p )
{
	return (54 * qRed( p ) + 183 * qGreen( p ) + 19 * qBlue( p ) + 128) >> 8;
}



// brightness of a point of the trace from the number of pixels falling there
static inline int trace( int count, double gain )
{
	return count ? qMin( 255, (int)(40 + 215 * sqrt( count * gain )) ) : 0;
}



void ScopeView::analyze()
{
	plot = QImage();
	for ( int i = 0; i < 4; ++i )
		bins[i].clear();

	if ( !source.isNull() ) {
		switch ( type ) {
			case HISTOGRAM: histogram(); break;
			case WAVEFORM: waveform( false ); break;
			case PARADE: waveform( true ); break;
			case VECTORSCOPE: vectorscope(); break;
		}
	}
	update();
}



void ScopeView::histogram()
{
	for ( int i = 0; i < 4; ++i )
		bins[i].fill( 0, 256 );

	int low = 0, high = 0;
	for ( int y = 0; y < source.height(); ++y ) {
		const QRgb *line = (const QRgb*)source.constScanLine( y );
		for ( int x = 0; x < source.width(); ++x ) {
			QRgb p = line[x];
			++bins[0][qRed( p )];
			++bins[1][qGreen( p )];
			++bins[2][qBlue( p )];
			++bins[3][luma( p )];
			// any channel against a wall
			low += qMin( qRed( p ), qMin( qGreen( p ), qBlue( p ) ) ) == 0;
			high += qMax( qRed( p ), qMax( qGreen( p ), qBlue( p ) ) ) == 255;
		}
	}
	double total = (double)source.width() * source.height();
	clippedLow = 100.0 * low / total;
	clippedHigh = 100.0 * high / total;
}



void ScopeView::waveform( bool parade )
{
	int w = source.width(), h = source.height();
	int panes = parade ? 3 : 1;
	QVector<int> counts( w * panes * 256, 0 );
	int width = w * panes;

	for ( int y = 0; y < h; ++y ) {
		const QRgb *line = (const QRgb*)source.constScanLine( y );
		for ( int x = 0; x < w; ++x ) {
			QRgb p = line[x];
			if ( parade ) {
				++counts[(255 - qRed( p )) * width + x];
				++counts[(255 - qGreen( p )) * width + w + x];
				++counts[(255 - qBlue( p )) * width + 2 * w + x];
			}
			else
				++counts[(255 - luma( p )) * width + x];
		}
	}

	plot = QImage( width, 256, QImage::Format_RGB32 );
	double gain = 8.0 / h;
	for ( int y = 0; y < 256; ++y ) {
		QRgb *line = (QRgb*)plot.scanLine( y );
		for ( int x = 0; x < width; ++x ) {
			int v = trace( counts[y * width + x], gain );
			if ( !parade )
				line[x] = qRgb( v * 3 / 4, v, v * 3 / 4 );
			else {
				int pane = x / w;
				line[x] = qRgb( pane == 0 ? v : v / 5, pane == 1 ? v : v / 5, pane == 2 ? v : v / 4 );
			}
		}
	}
}



void ScopeView::vectorscope()
{
	QVector<int> counts( VECTORSIZE * VECTORSIZE, 0 );
	QVector<QRgb> colors( VECTORSIZE * VECTORSIZE, 0 );
	for ( int y = 0; y < source.height(); ++y ) {
		const QRgb *line = (const QRgb*)source.constScanLine( y );
		for ( int x = 0; x < source.width(); ++x ) {
			QPointF c = chroma( qRed( line[x] ), qGreen( line[x] ), qBlue( line[x] ) );
			int px = qBound( 0, qRound( (c.x() + 0.5) * (VECTORSIZE - 1) ), VECTORSIZE - 1 );
			int py = qBound( 0, qRound( (0.5 - c.y()) * (VECTORSIZE - 1) ), VECTORSIZE - 1 );
			++counts[py * VECTORSIZE + px];
			colors[py * VECTORSIZE + px] = line[x];
		}
	}

	plot = QImage( VECTORSIZE, VECTORSIZE, QImage::Format_ARGB32 );
	double gain = 2000.0 / ((double)source.width() * source.height());
	for ( int y = 0; y < VECTORSIZE; ++y ) {
		QRgb *line = (QRgb*)plot.scanLine( y );
		for ( int x = 0; x < VECTORSIZE; ++x ) {
			int i = y * VECTORSIZE + x;
			if ( !counts[i] ) {
				line[x] = qRgba( 0, 0, 0, 0 );
				continue;
			}
			// tinted with the color it stands for, at full brightness
			int r = qRed( colors[i] ), g = qGreen( colors[i] ), b = qBlue( colors[i] );
			int max = qMax( 1, qMax( r, qMax( g, b ) ) );
			line[x] = qRgba( 80 + r * 175 / max, 80 + g * 175 / max, 80 + b * 175 / max, trace( counts[i], gain ) );
		}
	}
}



QRect ScopeView::plotArea() const
{
	if ( type == VECTORSCOPE ) {
		int side = qMin( width(), height() ) - 8;
		return QRect( (width() - side) / 2, (height() - side) / 2, side, side );
	}
	if ( type == HISTOGRAM )
		return QRect( 6, 18, width() - 12, height() - 24 );
	return QRect( 28, 6, width() - 34, height() - 12 );
}



void ScopeView::paintEvent( QPaintEvent* )
{
	QPainter p( this );
	p.fillRect( rect(), QColor( 24, 24, 24 ) );
	QRect r = plotArea();
	QFont f = font();
	f.setPixelSize( 10 );
	p.setFont( f );
	const QPen graticule( QColor( 90, 90, 90 ) );

	if ( type == HISTOGRAM ) {
		p.setPen( graticule );
		for ( int i = 0; i <= 4; ++i )
			p.drawLine( r.left() + i * (r.width() - 1) / 4, r.top(), r.left() + i * (r.width() - 1) / 4, r.bottom() );
		if ( bins[0].isEmpty() )
			return;

		// a flat area must not crush everything else
		QVector<int> sorted;
		for ( int i = 0; i < 4; ++i )
			sorted += bins[i];
		std::sort( sorted.begin(), sorted.end() );
		double scale = qMax( 1, sorted[sorted.size() * 98 / 100] );

		p.setRenderHint( QPainter::Antialiasing );
		const QColor colors[] = { QColor( 220, 60, 60 ), QColor( 60, 200, 60 ), QColor( 70, 100, 240 ), QColor( 230, 230, 230 ) };
		for ( int i = 0; i < 4; ++i ) {
			QPainterPath path;
			path.moveTo( r.left(), r.bottom() );
			for ( int v = 0; v < 256; ++v )
				path.lineTo( r.left() + v * (r.width() - 1) / 255.0, r.bottom() - qMin( 1.0, bins[i][v] / scale ) * (r.height() - 1) );
			path.lineTo( r.right(), r.bottom() );
			if ( i < 3 ) {
				p.setCompositionMode( QPainter::CompositionMode_Plus );
				QColor fill = colors[i];
				fill.setAlpha( 130 );
				p.fillPath( path, fill );
			}
			else {
				// luma, as a line
				p.setCompositionMode( QPainter::CompositionMode_SourceOver );
				p.strokePath( path, QPen( colors[i], 1 ) );
			}
		}
		p.setPen( clippedLow > 0.1 ? QColor( 255, 150, 80 ) : QColor( 150, 150, 150 ) );
		p.drawText( QRect( r.left(), 2, r.width(), 14 ), Qt::AlignLeft, tr("black: %1%").arg( clippedLow, 0, 'f', 1 ) );
		p.setPen( clippedHigh > 0.1 ? QColor( 255, 150, 80 ) : QColor( 150, 150, 150 ) );
		p.drawText( QRect( r.left(), 2, r.width(), 14 ), Qt::AlignRight, tr("white: %1%").arg( clippedHigh, 0, 'f', 1 ) );
	}
	else if ( type == VECTORSCOPE ) {
		QPointF center = QRectF( r ).center();
		double radius = r.width() / 2.0;
		p.setRenderHint( QPainter::Antialiasing );
		p.setPen( graticule );
		p.drawEllipse( center, radius, radius );
		p.drawLine( QPointF( r.left(), center.y() ), QPointF( r.right(), center.y() ) );
		p.drawLine( QPointF( center.x(), r.top() ), QPointF( center.x(), r.bottom() ) );

		// chroma of 1 maps to the side of the square
		auto toWidget = [&]( QPointF c ) { return QPointF( center.x() + c.x() * r.width(), center.y() - c.y() * r.height() ); };
		// targets: 75% color bars
		const int bars[6][3] = { {191,0,0}, {191,0,191}, {0,0,191}, {0,191,191}, {0,191,0}, {191,191,0} };
		const char *names[6] = { "R", "Mg", "B", "Cy", "G", "Yl" };
		for ( int i = 0; i < 6; ++i ) {
			QPointF t = toWidget( chroma( bars[i][0], bars[i][1], bars[i][2] ) );
			p.setPen( QColor( 150, 150, 150 ) );
			p.drawRect( QRectF( t.x() - 4, t.y() - 4, 8, 8 ) );
			p.drawText( t + QPointF( 6, -4 ), names[i] );
		}
		// skin tones of all complexions gather along this line
		p.setPen( QColor( 190, 140, 110 ) );
		double angle = 123.0 * M_PI / 180.0;
		p.drawLine( center, center + QPointF( cos( angle ), -sin( angle ) ) * radius );

		if ( !plot.isNull() ) {
			p.setRenderHint( QPainter::SmoothPixmapTransform );
			p.drawImage( r, plot );
		}
	}
	else {
		if ( !plot.isNull() )
			p.drawImage( r, plot );
		p.setCompositionMode( QPainter::CompositionMode_Plus );
		for ( int i = 0; i <= 4; ++i ) {
			int y = r.top() + i * (r.height() - 1) / 4;
			p.setPen( graticule );
			p.drawLine( r.left(), y, r.right(), y );
			p.setPen( QColor( 160, 160, 160 ) );
			p.drawText( QRect( 0, qBound( 0, y - 6, height() - 12 ), 25, 12 ), Qt::AlignRight | Qt::AlignVCenter, QString::number( 100 - i * 25 ) );
		}
	}

	// which one it is, when they are one above the other
	p.setCompositionMode( QPainter::CompositionMode_SourceOver );
	p.setPen( QColor( 120, 120, 120 ) );
	p.drawText( rect().adjusted( 0, 0, -4, -2 ), Qt::AlignRight | Qt::AlignBottom, caption );
}


// ---- the spectrum of the audio

#define SPECTRUMFLOOR -90.0f
#define SPECTRUMTOP 0.0f
#define SPECTRUMLOWHZ 20.0
#define SPECTRUMHIGHHZ 20000.0
// the levels fall at this speed, dB per second
#define SPECTRUMFALL 45.0f
#define SPECTRUMMS 33



// in place, n a power of two
static void fft( float *re, float *im, int n )
{
	for ( int i = 1, j = 0; i < n; ++i ) {
		int bit = n >> 1;
		for ( ; j & bit; bit >>= 1 )
			j ^= bit;
		j ^= bit;
		if ( i < j ) {
			qSwap( re[i], re[j] );
			qSwap( im[i], im[j] );
		}
	}
	for ( int len = 2; len <= n; len <<= 1 ) {
		double angle = -2.0 * M_PI / len;
		float wr = cos( angle ), wi = sin( angle );
		for ( int i = 0; i < n; i += len ) {
			float cr = 1, ci = 0;
			for ( int k = 0; k < len / 2; ++k ) {
				int a = i + k, b = i + k + len / 2;
				float tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
				re[b] = re[a] - tr;
				im[b] = im[a] - ti;
				re[a] += tr;
				im[a] += ti;
				float next = cr * wr - ci * wi;
				ci = cr * wi + ci * wr;
				cr = next;
			}
		}
	}
}



QVector<float> SpectrumView::spectrum( const float *samples )
{
	static QVector<float> window;
	static double sum = 0;
	if ( window.isEmpty() ) {
		window.resize( SIZE );
		for ( int i = 0; i < SIZE; ++i ) {
			window[i] = 0.5f - 0.5f * cos( 2.0 * M_PI * i / SIZE );
			sum += window[i];
		}
	}
	QVector<float> re( SIZE ), im( SIZE, 0.0f ), levels( SIZE / 2 );
	for ( int i = 0; i < SIZE; ++i )
		re[i] = samples[i] * window[i];
	fft( re.data(), im.data(), SIZE );
	for ( int k = 0; k < SIZE / 2; ++k ) {
		// a sine of amplitude 1 makes 1 here
		double magnitude = 2.0 * sqrt( (double)re[k] * re[k] + (double)im[k] * im[k] ) / sum;
		levels[k] = magnitude > 1e-6 ? (float)qBound( (double)SPECTRUMFLOOR, 20.0 * log10( magnitude ), 20.0 ) : SPECTRUMFLOOR;
	}
	return levels;
}



SpectrumView::SpectrumView( AudioMeter *m, QWidget *parent ) : QWidget( parent ),
	meter( m ),
	serial( 0 ),
	rate( 48000 ),
	lastTick( 0 )
{
	shown.fill( SPECTRUMFLOOR, SIZE / 2 );
	setMinimumSize( 256, 140 );
	clock.start();
	connect( &timer, SIGNAL(timeout()), this, SLOT(refresh()) );
}



void SpectrumView::showEvent( QShowEvent* )
{
	lastTick = clock.elapsed();
	timer.start( SPECTRUMMS );
}



void SpectrumView::hideEvent( QHideEvent* )
{
	timer.stop();
}



void SpectrumView::refresh()
{
	qint64 now = clock.elapsed();
	float fall = SPECTRUMFALL * qBound( 0.0f, (now - lastTick) / 1000.0f, 0.5f );
	lastTick = now;

	QVector<float> target;
	if ( meter ) {
		QVector<float> got( SIZE, 0.0f );
		quint32 changes;
		int r;
		int n = meter->lastSamples( got.data(), SIZE, &r, &changes );
		if ( changes != serial ) {
			serial = changes;
			idle.restart();
		}
		// what is still sounding, not what was played a while ago: paused, it falls to silence
		if ( n > 0 && idle.isValid() && idle.elapsed() < 300 ) {
			rate = r;
			// the samples are the older ones first: when there are fewer than needed, the start is silence
			QVector<float> samples( SIZE, 0.0f );
			memcpy( samples.data() + SIZE - n, got.constData(), n * sizeof( float ) );
			target = spectrum( samples.constData() );
		}
	}
	bool moving = false;
	for ( int k = 0; k < SIZE / 2; ++k ) {
		float goal = target.isEmpty() ? SPECTRUMFLOOR : target[k];
		float v = qMax( goal, shown[k] - fall );
		moving = moving || v != shown[k];
		shown[k] = v;
	}
	if ( moving )
		update();
}



QRect SpectrumView::plotArea() const
{
	return rect().adjusted( 30, 6, -6, -16 );
}



double SpectrumView::xOf( double hz, const QRect &r ) const
{
	double high = qMin( SPECTRUMHIGHHZ, rate / 2.0 );
	return r.left() + log( qMax( hz, SPECTRUMLOWHZ ) / SPECTRUMLOWHZ ) / log( high / SPECTRUMLOWHZ ) * (r.width() - 1);
}



void SpectrumView::paintEvent( QPaintEvent* )
{
	QPainter p( this );
	p.fillRect( rect(), QColor( 24, 24, 24 ) );
	QRect r = plotArea();
	QFont f = font();
	f.setPixelSize( 10 );
	p.setFont( f );
	const QPen graticule( QColor( 90, 90, 90 ) );
	const QColor text( 160, 160, 160 );

	// levels, every 20 dB
	for ( float db = SPECTRUMTOP; db >= SPECTRUMFLOOR + 1; db -= 20 ) {
		int y = r.top() + (int)((SPECTRUMTOP - db) / (SPECTRUMTOP - SPECTRUMFLOOR) * (r.height() - 1));
		p.setPen( graticule );
		p.drawLine( r.left(), y, r.right(), y );
		p.setPen( text );
		p.drawText( QRect( 0, qBound( 0, y - 6, height() - 12 ), 27, 12 ), Qt::AlignRight | Qt::AlignVCenter, QString::number( (int)db ) );
	}
	// frequencies, a line for each of the usual ones
	const double marks[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
	for ( double hz : marks ) {
		if ( hz > rate / 2.0 )
			continue;
		int x = (int)xOf( hz, r );
		bool main = hz == 100 || hz == 1000 || hz == 10000;
		p.setPen( main ? QPen( QColor( 110, 110, 110 ) ) : QPen( QColor( 55, 55, 55 ) ) );
		p.drawLine( x, r.top(), x, r.bottom() );
		if ( main ) {
			p.setPen( text );
			p.drawText( QRect( x - 20, r.bottom() + 2, 40, 12 ), Qt::AlignCenter, hz >= 1000 ? QString::number( hz / 1000 ) + "k" : QString::number( hz ) );
		}
	}

	// one value for each column of pixels: the highest of the frequencies it holds
	double high = qMin( SPECTRUMHIGHHZ, rate / 2.0 );
	double perBin = (double)rate / SIZE;
	QPainterPath path;
	path.moveTo( r.left(), r.bottom() );
	QVector<float> top( r.width() );
	for ( int i = 0; i < r.width(); ++i ) {
		double f1 = SPECTRUMLOWHZ * pow( high / SPECTRUMLOWHZ, (double)i / r.width() );
		double f2 = SPECTRUMLOWHZ * pow( high / SPECTRUMLOWHZ, (double)(i + 1) / r.width() );
		double k1 = f1 / perBin, k2 = f2 / perBin;
		float level;
		if ( k2 - k1 < 1.0 ) {
			// less than a bin: in between the two around
			double k = qMin( (k1 + k2) / 2, SIZE / 2 - 2.0 );
			int a = (int)k;
			level = shown[a] + (shown[a + 1] - shown[a]) * (float)(k - a);
		}
		else {
			level = SPECTRUMFLOOR;
			for ( int k = (int)k1; k <= (int)k2 && k < SIZE / 2; ++k )
				level = qMax( level, shown[k] );
		}
		top[i] = r.bottom() - qBound( 0.0f, (level - SPECTRUMFLOOR) / (SPECTRUMTOP - SPECTRUMFLOOR), 1.0f ) * (r.height() - 1);
		path.lineTo( r.left() + i, top[i] );
	}
	path.lineTo( r.right(), r.bottom() );
	path.closeSubpath();

	QLinearGradient gradient( 0, r.top(), 0, r.bottom() );
	gradient.setColorAt( 0.0, QColor( 255, 90, 60, 200 ) );
	gradient.setColorAt( 0.25, QColor( 255, 190, 60, 190 ) );
	gradient.setColorAt( 0.6, QColor( 70, 200, 110, 170 ) );
	gradient.setColorAt( 1.0, QColor( 40, 110, 200, 150 ) );
	p.fillPath( path, gradient );
	QPainterPath line;
	for ( int i = 0; i < r.width(); ++i ) {
		if ( i )
			line.lineTo( r.left() + i, top[i] );
		else
			line.moveTo( r.left(), top[0] );
	}
	p.setRenderHint( QPainter::Antialiasing );
	p.strokePath( line, QPen( QColor( 235, 235, 235 ), 1 ) );

	p.setPen( QColor( 120, 120, 120 ) );
	// at the top: the bottom holds the frequencies
	p.drawText( rect().adjusted( 0, 2, -4, 0 ), Qt::AlignRight | Qt::AlignTop, caption );
}



ScopePanel::ScopePanel( VideoWidget *video, AudioMeter *meter, QWidget *parent ) : QWidget( parent ),
	vw( video ),
	dirty( true ),
	grabbing( false )
{
	QVBoxLayout *box = new QVBoxLayout( this );
	box->setContentsMargins( 2, 2, 2, 2 );

	// the scopes shown are the ones checked in this list, which stays open while checking
	const QString names[TYPES] = { tr("Histogram"), tr("Waveform (luma)"), tr("RGB parade"), tr("Vectorscope"), tr("Audio spectrum") };
	chooser = new QToolButton( this );
	chooser->setText( tr("Scopes") );
	chooser->setPopupMode( QToolButton::InstantPopup );
	chooser->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );
	menu = new QMenu( chooser );
	chooser->setMenu( menu );
	box->addWidget( chooser );
	for ( int i = 0; i < TYPES; ++i ) {
		checks[i] = new QCheckBox( names[i], menu );
		checks[i]->setChecked( i == ScopeView::HISTOGRAM );
		QWidgetAction *action = new QWidgetAction( menu );
		action->setDefaultWidget( checks[i] );
		menu->addAction( action );
		connect( checks[i], SIGNAL(toggled(bool)), this, SLOT(checkChanged()) );
	}
	for ( int i = 0; i < 4; ++i ) {
		views[i] = new ScopeView( this );
		views[i]->setType( i );
		views[i]->setCaption( names[i] );
		box->addWidget( views[i], 1 );
	}
	spectrum = new SpectrumView( meter, this );
	spectrum->setCaption( names[SPECTRUM] );
	box->addWidget( spectrum, 1 );
	showChecked();

	connect( &timer, SIGNAL(timeout()), this, SLOT(tick()) );
}



// one is always shown
void ScopePanel::checkChanged()
{
	bool any = false;
	for ( int i = 0; i < TYPES; ++i )
		any = any || checks[i]->isChecked();
	if ( !any ) {
		QCheckBox *last = qobject_cast<QCheckBox*>( sender() );
		if ( last ) {
			last->blockSignals( true );
			last->setChecked( true );
			last->blockSignals( false );
		}
	}
	showChecked();
}



void ScopePanel::showChecked()
{
	for ( int i = 0; i < 4; ++i )
		views[i]->setVisible( checks[i]->isChecked() );
	spectrum->setVisible( checks[SPECTRUM]->isChecked() );
	dirty = true;
}



QList<int> ScopePanel::types() const
{
	QList<int> list;
	for ( int i = 0; i < TYPES; ++i ) {
		if ( checks[i]->isChecked() )
			list << i;
	}
	return list;
}



void ScopePanel::setTypes( const QList<int> &list )
{
	bool any = false;
	for ( int i = 0; i < TYPES; ++i )
		any = any || list.contains( i );
	for ( int i = 0; i < TYPES; ++i ) {
		checks[i]->blockSignals( true );
		checks[i]->setChecked( any ? list.contains( i ) : i == ScopeView::HISTOGRAM );
		checks[i]->blockSignals( false );
	}
	showChecked();
}



void ScopePanel::showEvent( QShowEvent* )
{
	dirty = true;
	timer.start( 40 );
}



void ScopePanel::hideEvent( QHideEvent* )
{
	timer.stop();
}



// The read back takes two ticks: asked on one, fetched on the next, so that
// the interface never waits for the GPU. About 12 updates per second.
void ScopePanel::tick()
{
	if ( grabbing ) {
		// the same picture for all of them
		QImage image = vw->finishScopeGrab();
		for ( int i = 0; i < 4; ++i ) {
			if ( checks[i]->isChecked() )
				views[i]->setImage( image );
		}
		grabbing = false;
	}
	else if ( dirty ) {
		dirty = false;
		// only the audio spectrum: nothing to read back
		bool video = false;
		for ( int i = 0; i < 4; ++i )
			video = video || checks[i]->isChecked();
		if ( !video )
			return;
		grabbing = vw->startScopeGrab( 480, 270 );
		if ( !grabbing ) {
			for ( int i = 0; i < 4; ++i )
				views[i]->setImage( QImage() );
		}
	}
}
