#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>

#include "speedcurvedialog.h"

namespace {

const double SECOND = 1000000.0;
const int MARGINLEFT = 46, MARGINRIGHT = 14, MARGINTOP = 12, MARGINBOTTOM = 26;
const double GRAB = 9.0;

}

const double SpeedGraph::MAXSPEED = 10.0;



SpeedGraph::SpeedGraph( QWidget *parent ) : QWidget( parent ), selected( 0 ), dragging( false ), axisEnd( SECOND ), clipEnd( 0 ), used( SECOND )
{
	setMouseTracking( true );
	setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Expanding );
	keys << TimeMap::Key( 0, 1 ) << TimeMap::Key( SECOND, 1 );
}



QPoint SpeedGraph::keyPosition( int index ) const
{
	return toPixel( keys.at( index ) ).toPoint();
}



QSize SpeedGraph::sizeHint() const { return QSize( 560, 300 ); }
QSize SpeedGraph::minimumSizeHint() const { return QSize( 320, 200 ); }



void SpeedGraph::setUsed( double length )
{
	used = qMax( 1.0, length );
}



double SpeedGraph::usedBefore( const QList<TimeMap::Key> &list, int count )
{
	double total = 0;
	for ( int i = 1; i < count; ++i )
		total += (list[i].time - list[i - 1].time) * (list[i].speed + list[i - 1].speed) / 2;
	return total;
}



bool SpeedGraph::solveEnd()
{
	int n = keys.count();
	if ( n < 2 )
		return false;
	double before = usedBefore( keys, n - 1 );
	const TimeMap::Key &prev = keys[n - 2];
	double left = used - before;
	if ( left <= 0 )
		return false;
	double time = prev.time + 2 * left / (prev.speed + keys[n - 1].speed);
	if ( time - prev.time < 20000 )
		return false;
	keys[n - 1].time = time;
	return true;
}



void SpeedGraph::setKeys( const QList<TimeMap::Key> &list )
{
	keys = list;
	if ( keys.count() < 2 )
		keys << TimeMap::Key( used, keys.isEmpty() ? 1 : keys.first().speed );
	keys[0].time = 0;
	// points which would be after the end are of no use
	while ( keys.count() > 2 && !solveEnd() )
		keys.removeAt( keys.count() - 2 );
	if ( !solveEnd() )
		keys.last().time = qMax( keys.first().time + 1.0, used / qMax( TimeMap::MINSPEED, keys.last().speed ) );
	selected = qBound( 0, selected, keys.count() - 1 );
	update();
}



void SpeedGraph::setAxis( double end, double clip )
{
	// at least as far as the last point
	axisEnd = qMax( end, keys.last().time * 1.05 );
	if ( axisEnd < 1 )
		axisEnd = SECOND;
	clipEnd = clip;
	update();
}



void SpeedGraph::select( int index )
{
	index = qBound( 0, index, keys.count() - 1 );
	if ( index == selected )
		return;
	selected = index;
	update();
	emit selectionChanged();
}



QRectF SpeedGraph::plot() const
{
	return QRectF( MARGINLEFT, MARGINTOP, qMax( 10, width() - MARGINLEFT - MARGINRIGHT ), qMax( 10, height() - MARGINTOP - MARGINBOTTOM ) );
}



// speeds go from MINSPEED to MAXSPEED, a decade being worth the same everywhere
QPointF SpeedGraph::toPixel( const TimeMap::Key &k ) const
{
	QRectF r = plot();
	double decades = std::log10( MAXSPEED / TimeMap::MINSPEED );
	double v = std::log10( qBound( TimeMap::MINSPEED, k.speed, MAXSPEED ) / TimeMap::MINSPEED ) / decades;
	return QPointF( r.left() + r.width() * k.time / axisEnd, r.bottom() - r.height() * v );
}



double SpeedGraph::timeAt( double x ) const
{
	QRectF r = plot();
	return qBound( 0.0, (x - r.left()) / r.width() * axisEnd, axisEnd );
}



double SpeedGraph::speedAtPixel( double y ) const
{
	QRectF r = plot();
	double decades = std::log10( MAXSPEED / TimeMap::MINSPEED );
	double v = qBound( 0.0, (r.bottom() - y) / r.height(), 1.0 );
	return qBound( TimeMap::MINSPEED, TimeMap::MINSPEED * std::pow( 10.0, v * decades ), MAXSPEED );
}



int SpeedGraph::keyAt( const QPointF &p ) const
{
	int best = -1;
	double bestDistance = GRAB * GRAB;
	for ( int i = 0; i < keys.count(); ++i ) {
		QPointF d = toPixel( keys[i] ) - p;
		double distance = d.x() * d.x() + d.y() * d.y();
		if ( distance <= bestDistance ) {
			best = i;
			bestDistance = distance;
		}
	}
	return best;
}



double SpeedGraph::limitTime( int index, double time ) const
{
	if ( index == 0 )
		return 0;
	const double gap = 1000;
	double low = keys[index - 1].time + gap;
	// the last point is where the curve ends: how far the one before it can go is for the file to say
	double high = index + 2 < keys.count() ? keys[index + 1].time - gap : 1e15;
	if ( high < low )
		return low;
	return qBound( low, time, high );
}



void SpeedGraph::setKey( int index, double time, double speed )
{
	if ( index < 0 || index >= keys.count() )
		return;
	speed = qBound( TimeMap::MINSPEED, speed, MAXSPEED );
	const QList<TimeMap::Key> before = keys;
	bool interior = index > 0 && index + 1 < keys.count();
	// the point goes from where it is to where it is asked to, as far as the curve still ends in the file
	auto place = [&]( double u ) {
		keys = before;
		keys[index].speed = before[index].speed + (speed - before[index].speed) * u;
		if ( interior )
			keys[index].time = limitTime( index, before[index].time + (time - before[index].time) * u );
		return solveEnd();
	};
	if ( !place( 1.0 ) ) {
		double low = 0, high = 1;
		for ( int i = 0; i < 30; ++i ) {
			double middle = (low + high) / 2;
			if ( place( middle ) )
				low = middle;
			else
				high = middle;
		}
		if ( !place( low ) )
			keys = before;
	}
	update();
	emit changed();
}



void SpeedGraph::addKeyAt( double time )
{
	// on the clip, and not on another point
	if ( time >= keys.last().time - 1000 )
		return;
	for ( const TimeMap::Key &k : keys ) {
		if ( qAbs( k.time - time ) < 1000 )
			return;
	}
	TimeMap m;
	m.setKeys( keys );
	const QList<TimeMap::Key> before = keys;
	int index = 0;
	while ( index < keys.count() && keys[index].time < time )
		++index;
	keys.insert( index, TimeMap::Key( time, m.speedAt( time ) ) );
	// on the curve: it still ends where it did
	if ( !solveEnd() ) {
		keys = before;
		return;
	}
	selected = index;
	update();
	emit selectionChanged();
	emit changed();
}



bool SpeedGraph::removeKey( int index )
{
	// the first one is the start of the curve, the last one its end, and a curve has two points
	if ( index <= 0 || index + 1 >= keys.count() )
		return false;
	keys.removeAt( index );
	// the curve changed, and the file may be used up before the last points
	while ( keys.count() > 2 && !solveEnd() )
		keys.removeAt( keys.count() - 2 );
	solveEnd();
	selected = qBound( 0, index - 1, keys.count() - 1 );
	update();
	emit selectionChanged();
	emit changed();
	return true;
}



void SpeedGraph::mousePressEvent( QMouseEvent *event )
{
	QPointF p = event->pos();
	int index = keyAt( p );
	if ( event->button() == Qt::RightButton ) {
		if ( index >= 0 )
			removeKey( index );
		return;
	}
	if ( event->button() != Qt::LeftButton )
		return;
	if ( index >= 0 ) {
		select( index );
		dragging = true;
	}
}



void SpeedGraph::mouseMoveEvent( QMouseEvent *event )
{
	if ( !dragging )
		return;
	QPointF p = event->pos();
	setKey( selected, timeAt( p.x() ), speedAtPixel( p.y() ) );
}



void SpeedGraph::mouseReleaseEvent( QMouseEvent *event )
{
	Q_UNUSED( event );
	if ( dragging ) {
		dragging = false;
		emit released();
	}
}



void SpeedGraph::mouseDoubleClickEvent( QMouseEvent *event )
{
	if ( event->button() != Qt::LeftButton )
		return;
	QPointF p = event->pos();
	if ( keyAt( p ) >= 0 || !plot().contains( p ) )
		return;
	addKeyAt( timeAt( p.x() ) );
	emit released();
}



void SpeedGraph::paintEvent( QPaintEvent *event )
{
	Q_UNUSED( event );
	QPainter p( this );
	p.setRenderHint( QPainter::Antialiasing );
	QRectF r = plot();
	QPalette pal = palette();
	p.fillRect( rect(), pal.color( QPalette::Base ) );
	QColor text = pal.color( QPalette::Text );
	QColor grid = text;
	grid.setAlpha( 40 );
	QColor accent = pal.color( QPalette::Highlight );

	// speeds: one line for each decade, a lighter one for 2 and 5 of them
	QFont small = font();
	small.setPointSizeF( small.pointSizeF() * 0.85 );
	p.setFont( small );
	for ( double decade = TimeMap::MINSPEED; decade <= MAXSPEED * 1.001; decade *= 10 ) {
		for ( double m : { 1.0, 2.0, 5.0 } ) {
			double s = decade * m;
			if ( s > MAXSPEED * 1.001 )
				continue;
			double y = toPixel( TimeMap::Key( 0, s ) ).y();
			QColor c = grid;
			if ( m != 1.0 )
				c.setAlpha( 18 );
			p.setPen( c );
			p.drawLine( QPointF( r.left(), y ), QPointF( r.right(), y ) );
			if ( m == 1.0 || s == 5 || s == 0.5 ) {
				p.setPen( text );
				p.drawText( QRectF( 0, y - 8, r.left() - 5, 16 ), Qt::AlignRight | Qt::AlignVCenter, QString::number( s, 'g', 3 ) + "x" );
			}
		}
	}
	// the normal speed
	{
		double y = toPixel( TimeMap::Key( 0, 1 ) ).y();
		QColor c = text;
		c.setAlpha( 110 );
		p.setPen( QPen( c, 1, Qt::DashLine ) );
		p.drawLine( QPointF( r.left(), y ), QPointF( r.right(), y ) );
	}
	// time
	double step = 1;
	while ( axisEnd / SECOND / step > 8 )
		step *= step < 5 ? 5 : 2;
	while ( axisEnd / SECOND / step < 3 && step > 0.1 )
		step /= 2;
	for ( double t = 0; t <= axisEnd / SECOND + 1e-9; t += step ) {
		double x = r.left() + r.width() * t * SECOND / axisEnd;
		p.setPen( grid );
		p.drawLine( QPointF( x, r.top() ), QPointF( x, r.bottom() ) );
		p.setPen( text );
		p.drawText( QRectF( x - 30, r.bottom() + 4, 60, 16 ), Qt::AlignHCenter | Qt::AlignTop, QString::number( t, 'g', 3 ) + " s" );
	}
	p.setPen( QPen( text, 1 ) );
	p.drawRect( r );

	// the end of the clip with this curve
	if ( clipEnd > 0 && clipEnd <= axisEnd ) {
		double x = r.left() + r.width() * clipEnd / axisEnd;
		QColor c = accent;
		c.setAlpha( 70 );
		p.fillRect( QRectF( x, r.top(), r.right() - x, r.height() ), c );
		p.setPen( QPen( accent, 1, Qt::DashLine ) );
		p.drawLine( QPointF( x, r.top() ), QPointF( x, r.bottom() ) );
		p.setPen( text );
		p.drawText( QRectF( x - 124, r.top() + 2, 120, 16 ), Qt::AlignRight | Qt::AlignTop, tr("end of the clip") );
	}

	// the curve, flat after the last point
	QPainterPath path;
	QPointF first = toPixel( keys.first() );
	path.moveTo( first );
	for ( int i = 1; i < keys.count(); ++i )
		path.lineTo( toPixel( keys[i] ) );
	QPointF last = toPixel( keys.last() );
	path.lineTo( r.right(), last.y() );
	p.setClipRect( r.adjusted( -1, -1, 1, 1 ) );
	p.setPen( QPen( accent, 2 ) );
	p.drawPath( path );
	p.setClipping( false );
	for ( int i = 0; i < keys.count(); ++i ) {
		QPointF c = toPixel( keys[i] );
		bool on = i == selected;
		p.setPen( QPen( on ? text : accent, on ? 2 : 1.5 ) );
		p.setBrush( on ? accent : pal.color( QPalette::Base ) );
		p.drawEllipse( c, on ? 6.0 : 5.0, on ? 6.0 : 5.0 );
	}
}



SpeedCurveDialog::SpeedCurveDialog( QWidget *parent, const TimeMap &map, double length, double used, bool reversed, bool mixPictures, bool useFlow )
	: QDialog( parent ), clipLength( length ), usedLength( used ), settingFields( false )
{
	// the one of the menu, translated there
	setWindowTitle( QCoreApplication::translate( "Timeline", "Clip speed" ) );
	QVBoxLayout *layout = new QVBoxLayout( this );
	QLabel *help = new QLabel( tr("Double-click on the curve to add a point, drag a point to change its time and speed, right-click on a point to remove it. "
		"The last point is the end of the clip: its speed is the one the clip ends at, and the clip gets as long as it needs to go through the same part of its file."), this );
	help->setWordWrap( true );
	layout->addWidget( help );

	// the usual case: one speed for the whole clip, typed and validated
	QHBoxLayout *quick = new QHBoxLayout();
	quick->addWidget( new QLabel( tr("Speed of the clip"), this ) );
	allBox = new QDoubleSpinBox( this );
	allBox->setToolTip( tr("The same speed all along the clip. With a curve, the mean speed is shown: a speed typed here replaces the curve.") );
	allBox->setDecimals( 2 );
	allBox->setRange( TimeMap::MINSPEED, SpeedGraph::MAXSPEED );
	allBox->setSingleStep( 0.1 );
	allBox->setSuffix( "x" );
	// a number which is being typed is not a speed yet
	allBox->setKeyboardTracking( false );
	quick->addWidget( allBox );
	quick->addStretch( 1 );
	layout->addLayout( quick );

	graph = new SpeedGraph( this );
	graph->setUsed( used );
	// the points of the clip, up to its end
	QList<TimeMap::Key> list;
	double end = map.timeOfSpan( used );
	foreach ( const TimeMap::Key &k, map.keyList() ) {
		if ( k.time < end - 1000 )
			list << k;
	}
	if ( list.isEmpty() )
		list << TimeMap::Key( 0, map.speedAt( 0 ) );
	list << TimeMap::Key( end, map.speedAt( end ) );
	graph->setKeys( list );
	initialKeys = graph->keyList();
	original = map;
	layout->addWidget( graph, 1 );

	QHBoxLayout *fields = new QHBoxLayout();
	fields->addWidget( new QLabel( tr("Point at"), this ) );
	timeBox = new QDoubleSpinBox( this );
	timeBox->setDecimals( 2 );
	timeBox->setRange( 0, 100000 );
	timeBox->setSuffix( " s" );
	// a number being typed is not the answer yet: writing it back would move the cursor, the digits typed next end up elsewhere
	timeBox->setKeyboardTracking( false );
	fields->addWidget( timeBox );
	fields->addWidget( new QLabel( tr("speed"), this ) );
	speedBox = new QDoubleSpinBox( this );
	speedBox->setDecimals( 2 );
	speedBox->setRange( TimeMap::MINSPEED, SpeedGraph::MAXSPEED );
	speedBox->setSingleStep( 0.1 );
	speedBox->setSuffix( "x" );
	speedBox->setKeyboardTracking( false );
	timeBox->installEventFilter( this );
	speedBox->installEventFilter( this );
	fields->addWidget( speedBox );
	addButton = new QPushButton( tr("Add a point"), this );
	removeButton = new QPushButton( tr("Remove the point"), this );
	fields->addWidget( addButton );
	fields->addWidget( removeButton );
	fields->addStretch( 1 );
	layout->addLayout( fields );

	// the three boxes one under the other, the length of the clip at the right
	QHBoxLayout *bottom = new QHBoxLayout();
	QVBoxLayout *boxes = new QVBoxLayout();
	reverse = new QCheckBox( tr("Reverse"), this );
	reverse->setChecked( reversed );
	boxes->addWidget( reverse );
	blend = new QCheckBox( tr("Mix the pictures when slow"), this );
	blend->setChecked( mixPictures );
	blend->setToolTip( tr("Where the clip goes slower than its file, a picture is a mix of the two pictures of the file around its moment, "
		"instead of the nearest one shown again and again. The motion is smoother, a fast one a little blurred.") );
	boxes->addWidget( blend );
	flow = new QCheckBox( tr("by optical flow"), this );
	flow->setChecked( useFlow );
	flow->setEnabled( mixPictures );
	flow->setToolTip( tr("The mix follows the motion between the two pictures instead of fading from one to the other: what moves goes "
		"through the moments between them. Slower to compute, and it can show flaws where things cross or appear.") );
	connect( blend, SIGNAL(toggled(bool)), flow, SLOT(setEnabled(bool)) );
	// it belongs to the mix, so it is set back a little
	QHBoxLayout *flowRow = new QHBoxLayout();
	flowRow->addSpacing( 22 );
	flowRow->addWidget( flow );
	boxes->addLayout( flowRow );
	bottom->addLayout( boxes );
	bottom->addStretch( 1 );
	lengthLabel = new QLabel( this );
	bottom->addWidget( lengthLabel, 0, Qt::AlignBottom );
	layout->addLayout( bottom );

	QDialogButtonBox *buttons = new QDialogButtonBox( QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this );
	layout->addWidget( buttons );
	connect( buttons, SIGNAL(accepted()), this, SLOT(accept()) );
	connect( buttons, SIGNAL(rejected()), this, SLOT(reject()) );

	connect( graph, SIGNAL(changed()), this, SLOT(curveChanged()) );
	connect( graph, SIGNAL(selectionChanged()), this, SLOT(selectionChanged()) );
	connect( graph, SIGNAL(released()), this, SLOT(followCurve()) );
	connect( timeBox, SIGNAL(valueChanged(double)), this, SLOT(pointEdited()) );
	connect( speedBox, SIGNAL(valueChanged(double)), this, SLOT(pointEdited()) );
	connect( addButton, SIGNAL(clicked()), this, SLOT(addPoint()) );
	connect( removeButton, SIGNAL(clicked()), this, SLOT(removePoint()) );
	connect( allBox, SIGNAL(valueChanged(double)), this, SLOT(setConstantSpeed(double)) );

	followCurve();
	selectionChanged();
	allBox->setFocus();
	allBox->selectAll();
}



bool SpeedCurveDialog::blends() const
{
	return blend->isChecked();
}



bool SpeedCurveDialog::flows() const
{
	return blend->isChecked() && flow->isChecked();
}



bool SpeedCurveDialog::isReversed() const
{
	return reverse->isChecked();
}



TimeMap SpeedCurveDialog::timeMap() const
{
	QList<TimeMap::Key> keys = graph->keyList();
	// not touched: the curve of the clip, as it was
	bool untouched = keys.count() == initialKeys.count();
	for ( int i = 0; untouched && i < keys.count(); ++i )
		untouched = keys[i].time == initialKeys[i].time && keys[i].speed == initialKeys[i].speed;
	if ( untouched )
		return original;
	bool same = true;
	for ( const TimeMap::Key &k : keys )
		same = same && qAbs( k.speed - keys.first().speed ) < 1e-9;
	TimeMap m;
	if ( same )
		m.setConstant( keys.first().speed );
	else
		m.setKeys( keys );
	return m;
}



double SpeedCurveDialog::newLength() const
{
	return timeMap().timeOfSpan( usedLength );
}



// the end of the clip moves with the curve: the time axis grows with it, and takes its time to shrink
void SpeedCurveDialog::curveChanged()
{
	double end = newLength();
	graph->setAxis( qMax( graph->axis(), end * 1.05 ), end );
	showLength();
	selectionChanged();
}



void SpeedCurveDialog::followCurve()
{
	double end = newLength();
	graph->setAxis( qMax( clipLength, end ) * 1.05, end );
	showLength();
}



bool SpeedCurveDialog::eventFilter( QObject *object, QEvent *event )
{
	if ( event->type() == QEvent::KeyPress && ( object == timeBox || object == speedBox ) ) {
		int key = static_cast<QKeyEvent*>( event )->key();
		if ( key == Qt::Key_Return || key == Qt::Key_Enter ) {
			// what is typed becomes the number of the point, and the window stays
			static_cast<QDoubleSpinBox*>( object )->interpretText();
			static_cast<QDoubleSpinBox*>( object )->selectAll();
			return true;
		}
	}
	return QDialog::eventFilter( object, event );
}



void SpeedCurveDialog::showLength()
{
	double end = newLength();
	lengthLabel->setText( tr("Clip length: %1 s, was %2 s").arg( end / SECOND, 0, 'f', 2 ).arg( clipLength / SECOND, 0, 'f', 2 ) );
	// the speed of the whole clip: the mean one, when it changes
	if ( end > 0 ) {
		QSignalBlocker blocker( allBox );
		allBox->setValue( usedLength / end );
	}
}



void SpeedCurveDialog::selectionChanged()
{
	int i = graph->current();
	QList<TimeMap::Key> keys = graph->keyList();
	if ( i < 0 || i >= keys.count() )
		return;
	settingFields = true;
	timeBox->setValue( keys[i].time / SECOND );
	speedBox->setValue( keys[i].speed );
	// the first point is the start of the clip, the last one its end
	timeBox->setEnabled( i > 0 && i + 1 < keys.count() );
	removeButton->setEnabled( i > 0 && i + 1 < keys.count() );
	settingFields = false;
}



void SpeedCurveDialog::pointEdited()
{
	if ( settingFields )
		return;
	graph->setKey( graph->current(), timeBox->value() * SECOND, speedBox->value() );
	// the point may not have gone as far as asked
	selectionChanged();
	followCurve();
}



void SpeedCurveDialog::removePoint()
{
	graph->removeKey( graph->current() );
	followCurve();
}



// in the middle of the biggest gap
void SpeedCurveDialog::addPoint()
{
	QList<TimeMap::Key> keys = graph->keyList();
	double best = 0, at = keys.last().time / 2;
	for ( int i = 0; i + 1 < keys.count(); ++i ) {
		double gap = keys[i + 1].time - keys[i].time;
		if ( gap > best ) {
			best = gap;
			at = keys[i].time + gap / 2;
		}
	}
	graph->addKeyAt( at );
	followCurve();
}



void SpeedCurveDialog::setConstantSpeed( double s )
{
	QList<TimeMap::Key> keys;
	keys << TimeMap::Key( 0, s ) << TimeMap::Key( usedLength / s, s );
	graph->setKeys( keys );
	graph->select( 0 );
	curveChanged();
	followCurve();
}
