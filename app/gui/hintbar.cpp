#include <QApplication>
#include <QKeyEvent>

#include "hintbar.h"



HintBar::HintBar( QWidget *parent ) : QLabel( parent ),
	context( NONE ),
	modifiers( Qt::NoModifier )
{
	setTextFormat( Qt::RichText );
	// a long text must not widen the window
	setSizePolicy( QSizePolicy::Ignored, QSizePolicy::Preferred );
	// to follow the keys wherever the focus is
	qApp->installEventFilter( this );
	update();
}



void HintBar::watch( QWidget *widget )
{
	watched.append( widget );
}



void HintBar::setContext( int c )
{
	if ( c == context )
		return;
	context = c;
	// the keys may have changed while another application had them
	modifiers = QApplication::queryKeyboardModifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier);
	update();
}



void HintBar::setModifiers( Qt::KeyboardModifiers m )
{
	m &= Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier;
	if ( m == modifiers )
		return;
	modifiers = m;
	update();
}



bool HintBar::eventFilter( QObject *object, QEvent *event )
{
	switch ( event->type() ) {
		case QEvent::KeyPress:
		case QEvent::KeyRelease: {
			QKeyEvent *e = (QKeyEvent*)event;
			Qt::KeyboardModifiers key = Qt::NoModifier;
			if ( e->key() == Qt::Key_Shift )
				key = Qt::ShiftModifier;
			else if ( e->key() == Qt::Key_Control )
				key = Qt::ControlModifier;
			else if ( e->key() == Qt::Key_Alt )
				key = Qt::AltModifier;
			// the event of a modifier key does not include itself
			if ( key )
				setModifiers( event->type() == QEvent::KeyPress ? e->modifiers() | key : e->modifiers() & ~key );
			break;
		}
		case QEvent::ApplicationDeactivate:
			setModifiers( Qt::NoModifier );
			break;
		case QEvent::Enter:
			if ( watched.contains( object ) )
				setContext( object->property( "hintContext" ).toInt() );
			break;
		case QEvent::Leave:
			if ( watched.contains( object ) )
				setContext( NONE );
			break;
		default:
			break;
	}
	return false;
}



QList<HintBar::Hint> HintBar::viewHints() const
{
	const Qt::KeyboardModifiers shift = Qt::ShiftModifier;
	return QList<Hint>() << Hint( shift, tr("Shift+wheel"), tr("zoom the view") )
		<< Hint( shift, tr("Shift+drag"), tr("move the view") )
		<< Hint( shift, tr("Shift+click"), tr("whole picture") );
}



QList<HintBar::Hint> HintBar::hints() const
{
	const Qt::KeyboardModifiers none = Qt::NoModifier, shift = Qt::ShiftModifier, ctrl = Qt::ControlModifier;
	QList<Hint> list;
	switch ( context ) {
		case CLIP:
			list << Hint( none, tr("Drag"), tr("move") )
				<< Hint( shift, tr("Shift"), tr("with the following clips") )
				<< Hint( ctrl | shift, tr("Ctrl+Shift"), tr("on all tracks") )
				<< Hint( Qt::AltModifier, tr("Alt"), tr("slip the content") )
				<< Hint( ctrl, tr("Ctrl"), tr("without snapping") )
				<< Hint( ctrl, tr("Ctrl+click"), tr("select several clips") )
				<< Hint( none, tr("M"), tr("mute the sound") )
				<< Hint( shift, tr("Shift+M"), tr("mute the picture") )
				<< Hint( none, tr("Del"), tr("delete") )
				<< Hint( shift, tr("Shift+Del"), tr("delete and close the gap") )
				<< Hint( ctrl | shift, tr("Ctrl+Shift+Del"), tr("on all tracks") );
			break;
		case CLIPEDGE:
			list << Hint( none, tr("Drag"), tr("shorten or lengthen") )
				<< Hint( shift, tr("Shift"), tr("with the following clips") )
				<< Hint( ctrl | shift, tr("Ctrl+Shift"), tr("on all tracks") )
				<< Hint( Qt::AltModifier, tr("Alt"), tr("roll the cut") )
				<< Hint( ctrl, tr("Ctrl"), tr("without snapping") );
			break;
		case SOURCES:
			list << Hint( none, tr("Drag"), tr("put the selection on the timeline") )
				<< Hint( ctrl, tr("Ctrl+click"), tr("select several sources") )
				<< Hint( shift, tr("Shift+click"), tr("select a range") )
				<< Hint( none, tr("Right click"), tr("menu") );
			break;
		case ANIMGRAPH:
			list << Hint( none, tr("Click"), tr("move the cursor") )
				<< Hint( none, tr("Double-click"), tr("add a key") )
				<< Hint( shift, tr("Shift+drag"), tr("select keys") )
				<< Hint( ctrl | shift, tr("Ctrl+Shift+drag"), tr("add to the selection") )
				<< Hint( ctrl, tr("Ctrl+wheel"), tr("zoom") )
				<< Hint( none, tr("Wheel"), tr("scroll") )
				<< Hint( ctrl, tr("Ctrl+C/X/V/A"), tr("copy, cut, paste, select all keys") )
				<< Hint( ctrl, tr("Ctrl+Left/Right"), tr("previous or next key") );
			break;
		case ANIMKEY:
			list << Hint( none, tr("Drag"), tr("value") )
				<< Hint( ctrl, tr("Ctrl"), tr("time") )
				<< Hint( shift, tr("Shift"), tr("both") )
				<< Hint( none, tr("Double-click"), tr("interpolation") )
				<< Hint( ctrl, tr("Ctrl+click"), tr("select several keys") )
				<< Hint( none, tr("Right click, Del"), tr("delete") )
				<< Hint( ctrl, tr("Ctrl+Left/Right"), tr("previous or next key") );
			break;
		case ANIMENDKEY:
			list << Hint( none, tr("Drag"), tr("value") )
				<< Hint( none, tr("Double-click"), tr("interpolation") )
				<< Hint( ctrl, tr("Ctrl+click"), tr("select several keys") )
				<< Hint( ctrl, tr("Ctrl+Left/Right"), tr("previous or next key") );
			break;
		case CROP:
			list << Hint( none, tr("Drag a side or corner"), tr("crop") )
				<< Hint( shift, tr("Shift+corner"), tr("keep the proportions") )
				<< Hint( none, tr("Drag inside"), tr("move the frame") );
			list << viewHints();
			break;
		case TRACK:
			list << Hint( none, tr("Click"), tr("move the playhead") )
				<< Hint( none, "I / O", tr("mark a zone") )
				<< Hint( shift, tr("Shift+drag"), tr("select with a rectangle") )
				<< Hint( ctrl | shift, tr("Ctrl+Shift+drag"), tr("add to the selection") )
				<< Hint( ctrl, tr("Ctrl+drag"), tr("scroll") )
				<< Hint( ctrl, tr("Ctrl+wheel"), tr("zoom") )
				<< Hint( ctrl | shift, tr("Ctrl+Shift+wheel"), tr("track height") )
				<< Hint( none, tr("Right click"), tr("add or delete tracks") );
			break;
		case RULER:
			list << Hint( none, tr("Click or drag"), tr("move the playhead") )
				<< Hint( none, "I / O", tr("mark a zone") )
				<< Hint( ctrl, tr("Ctrl+wheel"), tr("zoom") );
			break;
		case TRACKMARGIN:
			list << Hint( none, tr("Click"), tr("choose the active track") )
				<< Hint( none, tr("Click the speaker or the eye"), tr("mute or unmute the sound or the picture of the track") );
			break;
		case OVERVIEW:
			list << Hint( none, tr("Drag the frame"), tr("scroll") )
				<< Hint( none, tr("Drag a side"), tr("zoom") )
				<< Hint( none, tr("Click"), tr("show this place") )
				<< Hint( none, tr("Wheel"), tr("scroll") )
				<< Hint( ctrl, tr("Ctrl+wheel"), tr("zoom") );
			break;
		case GRAPH:
			list << Hint( none, tr("Drag"), tr("reorder") )
				<< Hint( none, tr("Click the dot"), tr("disable or enable") )
				<< Hint( none, tr("Double-click"), tr("show in the timeline") )
				<< Hint( ctrl, tr("Ctrl+click"), tr("select several effects") )
				<< Hint( none, tr("Del"), tr("delete") )
				<< Hint( none, tr("Right click"), tr("copy, delete") );
			break;
		case EFFECTLIST:
			list << Hint( none, tr("Click"), tr("demonstration in the player") )
				<< Hint( none, tr("Drag"), tr("put it on the clip") )
				<< Hint( none, tr("Double-click"), tr("add after the others") );
			break;
		case PREVIEW:
			list << Hint( none, "I / O", tr("in and out points") )
				<< Hint( none, tr("Drag the picture"), tr("put the source on the timeline") )
				<< Hint( none, ",", tr("insert at the playhead") )
				<< Hint( ctrl, tr("Ctrl+,"), tr("on all tracks") )
				<< Hint( none, ";", tr("overwrite") );
			list << viewHints();
			break;
		case PICTURE:
			list << Hint( none, tr("Drag the picture"), tr("put the source on the timeline") )
				<< Hint( none, ",", tr("insert at the playhead") )
				<< Hint( ctrl, tr("Ctrl+,"), tr("on all tracks") )
				<< Hint( none, ";", tr("overwrite") );
			list << viewHints();
			break;
		case PLAYER:
			list = viewHints();
			break;
		default:
			break;
	}
	return list;
}



void HintBar::update()
{
	QStringList parts;
	foreach ( const Hint &h, hints() ) {
		QString part = QString( "<b>%1</b> : %2" ).arg( h.gesture.toHtmlEscaped() ).arg( h.action.toHtmlEscaped() );
		if ( h.modifiers != Qt::NoModifier && h.modifiers == modifiers )
			part = "<span style=\"background-color:#ffaa00; color:#000000;\">&nbsp;" + part + "&nbsp;</span>";
		parts << part;
	}
	// never empty, so that the bar keeps its height
	setText( parts.isEmpty() ? "&nbsp;" : parts.join( "&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;" ) );
}
