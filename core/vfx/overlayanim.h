#ifndef OVERLAYANIM_H
#define OVERLAYANIM_H

#include <math.h>

#include <QCoreApplication>
#include <QImage>
#include <QPainter>
#include <QRect>
#include <QStringList>



// How an object put over the picture appears at the beginning of its clip and leaves at the end: the same for all of them.
class OverlayAnimation
{
public:
	// Slide: the object comes from the outside of the picture. Mask: it comes from one of its own sides, and is only seen inside
	// its own rectangle. Wipe: it is uncovered from one of its sides.
	enum Kind { NONE, FADE, POP, SLIDELEFT, SLIDERIGHT, SLIDETOP, SLIDEBOTTOM, MASKLEFT, MASKRIGHT, MASKTOP, MASKBOTTOM,
		WIPELEFT, WIPERIGHT, WIPETOP, WIPEBOTTOM, KINDCOUNT };

	static QStringList names()
	{
		const char *list[] = { QT_TRANSLATE_NOOP( "OverlayAnimation", "None" ), QT_TRANSLATE_NOOP( "OverlayAnimation", "Fade" ),
			QT_TRANSLATE_NOOP( "OverlayAnimation", "Pop" ),
			QT_TRANSLATE_NOOP( "OverlayAnimation", "Slide from the left" ), QT_TRANSLATE_NOOP( "OverlayAnimation", "Slide from the right" ),
			QT_TRANSLATE_NOOP( "OverlayAnimation", "Slide from the top" ), QT_TRANSLATE_NOOP( "OverlayAnimation", "Slide from the bottom" ),
			QT_TRANSLATE_NOOP( "OverlayAnimation", "Come out on the left" ), QT_TRANSLATE_NOOP( "OverlayAnimation", "Come out on the right" ),
			QT_TRANSLATE_NOOP( "OverlayAnimation", "Come out on the top" ), QT_TRANSLATE_NOOP( "OverlayAnimation", "Come out on the bottom" ),
			QT_TRANSLATE_NOOP( "OverlayAnimation", "Wipe from the left" ), QT_TRANSLATE_NOOP( "OverlayAnimation", "Wipe from the right" ),
			QT_TRANSLATE_NOOP( "OverlayAnimation", "Wipe from the top" ), QT_TRANSLATE_NOOP( "OverlayAnimation", "Wipe from the bottom" ) };
		QStringList names;
		for ( int i = 0; i < KINDCOUNT; ++i )
			names << QCoreApplication::translate( "OverlayAnimation", list[i] );
		return names;
	}

	struct State {
		State() : v( 1 ), shown( 1 ), zoom( 1 ), away( 0 ), reveal( 1 ) {}
		double v;       // 0 hidden, 1 fully there, in a straight line between the two
		double shown;   // what is left of the opacity
		double zoom;    // of the size
		double away;    // 1 outside, 0 at its place, for the slides and the masks
		double reveal;  // how much of it is uncovered, for the wipes
	};

	// At "time" in a clip of "length" seconds: the appearance lasts "in" seconds after "delay", the disappearance "out" before the end.
	static State at( int kind, double time, double length, double in, double out, double delay )
	{
		State s;
		if ( length <= 0 )
			return s;
		double v = 1.0, t = time - delay;
		if ( t < 0 )
			v = 0;
		else if ( in > 0 )
			v = qMin( v, t / in );
		if ( out > 0 )
			v = qMin( v, (length - time) / out );
		// Times are rounded: the end of the appearance, exactly on a frame, must not come out as 0.9999999
		s.v = v > 1.0 - 1e-4 ? 1.0 : qBound( 0.0, v, 1.0 );
		double eased = 1.0 - pow( 1.0 - s.v, 3.0 );
		if ( kind == FADE )
			s.shown = s.v;
		else if ( kind == POP ) {
			// ease out with a rebound
			const double c1 = 1.70158, c3 = c1 + 1.0, u = s.v - 1.0;
			s.zoom = qMax( 0.0, 1.0 + c3 * u * u * u + c1 * u * u );
			s.shown = qMin( 1.0, s.v * 4.0 );
		}
		else if ( kind >= SLIDELEFT && kind <= MASKBOTTOM )
			s.away = 1.0 - eased;
		else if ( kind >= WIPELEFT && kind <= WIPEBOTTOM )
			s.reveal = eased;
		return s;
	}

	static bool isSlide( int kind ) { return kind >= SLIDELEFT && kind <= SLIDEBOTTOM; }
	static bool isMask( int kind ) { return kind >= MASKLEFT && kind <= MASKBOTTOM; }
	static bool isWipe( int kind ) { return kind >= WIPELEFT && kind <= WIPEBOTTOM; }

	// The picture of an object cut by a mask or a wipe. "box" is the rectangle of the object in the picture.
	static QImage cut( const QImage &image, const QRect &box, int kind, const State &s )
	{
		if ( image.isNull() || ( !isMask( kind ) && !isWipe( kind ) ) || ( s.away <= 0 && s.reveal >= 1 ) )
			return image;
		QImage out( image.size(), QImage::Format_ARGB32_Premultiplied );
		out.fill( Qt::transparent );
		QPainter p( &out );
		QRect seen( 0, 0, image.width(), image.height() );
		QPoint shift;
		if ( isMask( kind ) ) {
			// it moves in its rectangle, which stops it on the side it comes from
			if ( kind == MASKLEFT || kind == MASKRIGHT ) {
				seen.setLeft( box.left() );
				seen.setRight( box.right() );
				shift.setX( qRound( ( kind == MASKLEFT ? -1 : 1 ) * s.away * box.width() ) );
			}
			else {
				seen.setTop( box.top() );
				seen.setBottom( box.bottom() );
				shift.setY( qRound( ( kind == MASKTOP ? -1 : 1 ) * s.away * box.height() ) );
			}
		}
		else {
			double r = qBound( 0.0, s.reveal, 1.0 );
			int cutW = qRound( box.width() * r ), cutH = qRound( box.height() * r );
			if ( r <= 0 )
				seen = QRect();
			else if ( kind == WIPELEFT )
				seen.setRight( box.left() + cutW - 1 );
			else if ( kind == WIPERIGHT )
				seen.setLeft( box.right() + 1 - cutW );
			else if ( kind == WIPETOP )
				seen.setBottom( box.top() + cutH - 1 );
			else
				seen.setTop( box.bottom() + 1 - cutH );
		}
		p.setClipRect( seen );
		p.drawImage( shift, image );
		return out;
	}
};

#endif //OVERLAYANIM_H
