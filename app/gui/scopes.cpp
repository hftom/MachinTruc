#include <math.h>

#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <QVector>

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



ScopePanel::ScopePanel( VideoWidget *video, QWidget *parent ) : QWidget( parent ),
	vw( video ),
	dirty( true ),
	grabbing( false )
{
	QVBoxLayout *box = new QVBoxLayout( this );
	box->setContentsMargins( 2, 2, 2, 2 );

	// the scopes shown are the ones checked in this list, which stays open while checking
	const QString names[4] = { tr("Histogram"), tr("Waveform (luma)"), tr("RGB parade"), tr("Vectorscope") };
	chooser = new QToolButton( this );
	chooser->setText( tr("Scopes") );
	chooser->setPopupMode( QToolButton::InstantPopup );
	chooser->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );
	menu = new QMenu( chooser );
	chooser->setMenu( menu );
	box->addWidget( chooser );
	for ( int i = 0; i < 4; ++i ) {
		checks[i] = new QCheckBox( names[i], menu );
		checks[i]->setChecked( i == ScopeView::HISTOGRAM );
		QWidgetAction *action = new QWidgetAction( menu );
		action->setDefaultWidget( checks[i] );
		menu->addAction( action );
		connect( checks[i], SIGNAL(toggled(bool)), this, SLOT(checkChanged()) );

		views[i] = new ScopeView( this );
		views[i]->setType( i );
		views[i]->setCaption( names[i] );
		box->addWidget( views[i], 1 );
	}
	showChecked();

	connect( &timer, SIGNAL(timeout()), this, SLOT(tick()) );
}



// one is always shown
void ScopePanel::checkChanged()
{
	bool any = false;
	for ( int i = 0; i < 4; ++i )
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
	dirty = true;
}



QList<int> ScopePanel::types() const
{
	QList<int> list;
	for ( int i = 0; i < 4; ++i ) {
		if ( checks[i]->isChecked() )
			list << i;
	}
	return list;
}



void ScopePanel::setTypes( const QList<int> &list )
{
	bool any = false;
	for ( int i = 0; i < 4; ++i )
		any = any || list.contains( i );
	for ( int i = 0; i < 4; ++i ) {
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
		grabbing = vw->startScopeGrab( 480, 270 );
		if ( !grabbing ) {
			for ( int i = 0; i < 4; ++i )
				views[i]->setImage( QImage() );
		}
	}
}
