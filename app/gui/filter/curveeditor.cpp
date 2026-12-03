#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "curveeditor.h"

#define GRABRADIUS 9.0



static QColor channelColor( int c )
{
	switch ( c ) {
		case CurveSet::RED: return QColor( 240, 80, 80 );
		case CurveSet::GREEN: return QColor( 80, 210, 80 );
		case CurveSet::BLUE: return QColor( 90, 130, 255 );
		default: return QColor( 235, 235, 235 );
	}
}



CurveCanvas::CurveCanvas( CurveSet *s, QWidget *parent ) : QWidget( parent ),
	set( s ),
	channel( CurveSet::MASTER ),
	dragged( -1 )
{
	setMinimumSize( 200, 200 );
	setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );
	setCursor( Qt::CrossCursor );
}



void CurveCanvas::setChannel( int c )
{
	channel = c;
	dragged = -1;
	update();
}



QRectF CurveCanvas::area() const
{
	// room for the points on the borders
	return QRectF( 6, 6, width() - 12, height() - 12 );
}



QPointF CurveCanvas::toWidget( const QPointF &p ) const
{
	QRectF r = area();
	return QPointF( r.left() + p.x() * r.width(), r.bottom() - p.y() * r.height() );
}



QPointF CurveCanvas::toCurve( const QPointF &p ) const
{
	QRectF r = area();
	return QPointF( qBound( 0.0, (p.x() - r.left()) / r.width(), 1.0 ), qBound( 0.0, (r.bottom() - p.y()) / r.height(), 1.0 ) );
}



int CurveCanvas::pointAt( const QPointF &pos ) const
{
	const QVector<QPointF> &points = set->curves[channel].points;
	int best = -1;
	double dist = GRABRADIUS * GRABRADIUS;
	for ( int i = 0; i < points.count(); ++i ) {
		QPointF d = toWidget( points[i] ) - pos;
		double l = d.x() * d.x() + d.y() * d.y();
		if ( l <= dist ) {
			dist = l;
			best = i;
		}
	}
	return best;
}



void CurveCanvas::mousePressEvent( QMouseEvent *e )
{
	QVector<QPointF> &points = set->curves[channel].points;
	int i = pointAt( e->pos() );

	if ( e->button() == Qt::RightButton ) {
		// two points at least
		if ( i >= 0 && points.count() > 2 ) {
			points.remove( i );
			dragged = -1;
			update();
			emit changed();
		}
		return;
	}
	if ( e->button() != Qt::LeftButton )
		return;

	if ( i < 0 ) {
		// add a point where clicked, unless too close to another one
		QPointF p = toCurve( e->pos() );
		for ( i = 0; i < points.count() && points[i].x() < p.x(); ++i )
			;
		if ( (i > 0 && p.x() - points[i - 1].x() < CurveSet::minGap())
			|| (i < points.count() && points[i].x() - p.x() < CurveSet::minGap()) )
			return;
		points.insert( i, p );
		update();
		emit changed();
	}
	dragged = i;
}



void CurveCanvas::mouseMoveEvent( QMouseEvent *e )
{
	if ( dragged < 0 )
		return;
	QVector<QPointF> &points = set->curves[channel].points;
	QPointF p = toCurve( e->pos() );
	// stay between the neighbours
	double low = dragged > 0 ? points[dragged - 1].x() + CurveSet::minGap() : 0.0;
	double high = dragged < points.count() - 1 ? points[dragged + 1].x() - CurveSet::minGap() : 1.0;
	p.setX( qBound( low, p.x(), high ) );
	if ( p != points[dragged] ) {
		points[dragged] = p;
		update();
		emit changed();
	}
}



void CurveCanvas::mouseReleaseEvent( QMouseEvent* )
{
	dragged = -1;
}



void CurveCanvas::paintEvent( QPaintEvent* )
{
	QPainter p( this );
	p.setRenderHint( QPainter::Antialiasing );
	QRectF r = area();
	p.fillRect( r, QColor( 28, 28, 28 ) );

	p.setPen( QColor( 70, 70, 70 ) );
	for ( int i = 0; i <= 4; ++i ) {
		double x = r.left() + i * r.width() / 4, y = r.top() + i * r.height() / 4;
		p.drawLine( QPointF( x, r.top() ), QPointF( x, r.bottom() ) );
		p.drawLine( QPointF( r.left(), y ), QPointF( r.right(), y ) );
	}
	p.setPen( QPen( QColor( 110, 110, 110 ), 1, Qt::DashLine ) );
	p.drawLine( r.bottomLeft(), r.topRight() );

	// the other curves, faintly, then the edited one
	for ( int pass = 0; pass < 2; ++pass ) {
		for ( int c = 0; c < CurveSet::COUNT; ++c ) {
			if ( (c == channel) != (pass == 1) )
				continue;
			const Curve &curve = set->curves[c];
			if ( pass == 0 && curve.points == Curve().points )
				continue;
			QPainterPath path;
			for ( int i = 0; i <= 200; ++i ) {
				QPointF point = toWidget( QPointF( i / 200.0, curve.valueAt( i / 200.0 ) ) );
				i ? path.lineTo( point ) : path.moveTo( point );
			}
			QColor color = channelColor( c );
			if ( pass == 0 )
				color.setAlpha( 80 );
			p.setPen( QPen( color, pass ? 2 : 1 ) );
			p.drawPath( path );
		}
	}

	p.setPen( QPen( Qt::black, 1 ) );
	p.setBrush( channelColor( channel ) );
	foreach ( QPointF point, set->curves[channel].points )
		p.drawEllipse( toWidget( point ), 4.5, 4.5 );
}



CurveEditor::CurveEditor( QWidget *parent, Parameter *p ) : ParameterWidget( parent, p )
{
	set = CurveSet::fromString( p->value.toString() );

	box = new QBoxLayout( QBoxLayout::TopToBottom );
	box->setContentsMargins( 0, 0, 0, 0 );

	QBoxLayout *row = new QBoxLayout( QBoxLayout::LeftToRight );
	QLabel *label = new QLabel( p->name );
	widgets.append( label );
	row->addWidget( label );
	combo = new QComboBox();
	widgets.append( combo );
	combo->addItem( tr("Master") );
	combo->addItem( tr("Red") );
	combo->addItem( tr("Green") );
	combo->addItem( tr("Blue") );
	row->addWidget( combo, 1 );
	QToolButton *resetBtn = new QToolButton();
	resetBtn->setText( tr("Reset") );
	resetBtn->setToolTip( tr("Reset this curve") );
	widgets.append( resetBtn );
	row->addWidget( resetBtn );
	box->addLayout( row );

	canvas = new CurveCanvas( &set );
	canvas->setToolTip( tr("Click to add a point, drag to move it, right click to remove it") );
	widgets.append( canvas );
	box->addWidget( canvas );

	connect( combo, SIGNAL(currentIndexChanged(int)), this, SLOT(channelChanged(int)) );
	connect( canvas, SIGNAL(changed()), this, SLOT(curveChanged()) );
	connect( resetBtn, SIGNAL(clicked()), this, SLOT(reset()) );
}



void CurveEditor::channelChanged( int c )
{
	canvas->setChannel( c );
}



void CurveEditor::curveChanged()
{
	emit valueChanged( param, QVariant( set.toString() ) );
}



void CurveEditor::reset()
{
	set.curves[combo->currentIndex()] = Curve();
	canvas->setChannel( combo->currentIndex() );
	curveChanged();
}
