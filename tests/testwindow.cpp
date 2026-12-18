#include <QMessageBox>
#include "testwindow.h"

#include <QApplication>
#include <QDialog>
#include <QTimer>
#include <QFile>
#include <QGraphicsSceneMouseEvent>
#include <QListWidget>
#include <QOffscreenSurface>
#include <QOpenGLContext>

#include "gui/projectclipspage.h"
#include "input/input_ff.h"
#include "timeline/typeitem.h"
#include "DarkStyle.h"



namespace {

class Hidden : public QObject
{
public:
	bool eventFilter( QObject *object, QEvent *event ) {
		if ( event->type() == QEvent::Polish && object->isWidgetType() && static_cast<QWidget*>(object)->isWindow() )
			static_cast<QWidget*>(object)->setAttribute( Qt::WA_DontShowOnScreen );
		return false;
	}
};

TopWindow *window = NULL;
QStringList unexpected;

void closeUnexpected()
{
	QWidget *w = QApplication::activePopupWidget();
	if ( !w )
		w = QApplication::activeModalWidget();
	if ( !w )
		return;
	unexpected << w->windowTitle() + " " + w->metaObject()->className();
	if ( QMessageBox *box = qobject_cast<QMessageBox*>( w ) )
		unexpected.last() += ": " + box->text();
	if ( QDialog *dialog = qobject_cast<QDialog*>( w ) )
		dialog->done( QDialog::Rejected );
	w->hide();
}

}



bool TestWindow::available()
{
	static int result = -1;
	if ( result < 0 ) {
		QOffscreenSurface surface;
		surface.create();
		QOpenGLContext context;
		result = QGuiApplication::platformName() == "xcb" && context.create() && context.makeCurrent( &surface );
		if ( result )
			context.doneCurrent();
	}
	return result;
}



QStringList TestWindow::unexpectedWindows()
{
	QStringList list = unexpected;
	unexpected.clear();
	return list;
}



TopWindow* TestWindow::get()
{
	if ( !window ) {
		static Hidden hidden;
		qApp->installEventFilter( &hidden );
		static QTimer watch;
		QObject::connect( &watch, &QTimer::timeout, closeUnexpected );
		watch.start( 10 );
		QApplication::setStyle( new DarkStyle );
		// never deleted: the application only ends with its threads running
		window = new TopWindow();
		// the engine of the window has no context here: the video surface may get one
		// (when it is painted), the threads of the engine are not to be started by it
		QObject::disconnect( window->vw, SIGNAL(newComposerContext(GLWorkContext*)), 0, 0 );
		QObject::disconnect( window->vw, SIGNAL(newMetronomContext(GLWorkContext*)), 0, 0 );
		QObject::disconnect( window->vw, SIGNAL(newThumbContext(GLWorkContext*)), 0, 0 );
	}
	return window;
}



void TestWindow::reset()
{
	TopWindow *w = get();
	w->savedState = w->projectState();
	w->currentProjectFile.clear();
	w->timelineStackedWidget->setCurrentIndex( 0 );
	w->switchButton->setChecked( true );
	w->newProject();
	w->timeline->setTrackHeight( TRACKHEIGHTDEFAULT );
	w->timeline->cursor->setActiveTrack( 0 );
	w->timeline->moveCursor( 0 );
	w->hintBar->setContext( HintBar::NONE );
	QApplication::sendPostedEvents();
}



Source* TestWindow::addSource( const QString &name, double seconds, double fps )
{
	QString path = QDir::currentPath() + "/" + name + ".mp4";
	QFile::copy( "test.mp4", path );
	InputFF probe;
	Profile profile;
	probe.probe( path, &profile );
	profile.setStreamDuration( seconds * SECONDS );
	profile.setVideoFrameRate( fps );
	profile.setVideoFrameDuration( SECONDS / fps );
	Source *source = new Source( InputBase::FFMPEG, path, profile );
	QPixmap pixmap( 40, 30 );
	pixmap.fill( Qt::red );
	get()->sourcePage->addSource( pixmap, source );
	return source;
}



Clip* TestWindow::addClip( Source *source, int track, double position, double length, double fileStart )
{
	Timeline *timeline = get()->timeline;
	Scene *scene = get()->sampler->getCurrentScene();
	while ( scene->tracks.count() <= track )
		timeline->addTrack( scene->tracks.count(), true );
	Clip *clip = scene->createClip( source, position * SECONDS,
		source->getProfile().getStreamStartTime() + fileStart * SECONDS, length * SECONDS );
	scene->addClip( clip, track );
	ClipViewItem *item = new ClipViewItem( clip, timeline->zoom );
	item->setParentItem( timeline->tracks.at( track ) );
	timeline->updateTransitions( item, false );
	return clip;
}



ClipViewItem* TestWindow::view( Clip *clip )
{
	return get()->timeline->getClipViewItem( clip, -1 );
}



QString TestWindow::layout( int track )
{
	Scene *scene = get()->sampler->getCurrentScene();
	QStringList list;
	auto seconds = []( double t ) { return QString::number( qRound( t / SECONDS * 10 ) / 10.0 ); };
	for ( int i = 0; i < scene->tracks.at( track )->clipCount(); ++i ) {
		Clip *c = scene->tracks.at( track )->clipAt( i );
		list << QString( "%1+%2(%3)" ).arg( seconds( c->position() ) ).arg( seconds( c->length() ) )
			.arg( seconds( c->start() - c->getSource()->getProfile().getStreamStartTime() ) );
	}
	return list.join( " " );
}



bool TestWindow::viewsAgree()
{
	Scene *scene = get()->sampler->getCurrentScene();
	Timeline *timeline = get()->timeline;
	for ( int t = 0; t < scene->tracks.count(); ++t ) {
		int views = 0;
		foreach ( QGraphicsItem *item, timeline->tracks.at( t )->childItems() )
			views += item->data( DATAITEMTYPE ).toInt() == TYPECLIP;
		if ( views != scene->tracks.at( t )->clipCount() )
			return false;
		for ( int i = 0; i < scene->tracks.at( t )->clipCount(); ++i ) {
			Clip *c = scene->tracks.at( t )->clipAt( i );
			ClipViewItem *item = timeline->getClipViewItem( c, t );
			if ( !item || qAbs( item->getPosition() - c->position() ) > 1000 || qAbs( item->getLength() - c->length() ) > 1000 )
				return false;
		}
	}
	return true;
}



void TestWindow::drag( Clip *clip, int edge, double seconds, Qt::KeyboardModifiers modifiers, int toTrack )
{
	ClipViewItem *item = view( clip );
	QPointF local( edge == 2 ? item->rect().width() - 2 : (edge == 1 ? 2 : item->rect().width() / 2), item->rect().height() / 2 );
	QPointF from = item->mapToScene( local );
	double pixels = seconds * SECONDS / get()->timeline->zoom;
	double down = toTrack < 0 ? 0 : get()->timeline->tracks.at( toTrack )->sceneBoundingRect().center().y() - from.y();
	// not taken for a double click
	item->lastTime = QDateTime::currentDateTime().addSecs( -10 );

	QGraphicsSceneMouseEvent press( QEvent::GraphicsSceneMousePress );
	press.setButtons( Qt::LeftButton );
	press.setButton( Qt::LeftButton );
	press.setModifiers( modifiers );
	press.setPos( local );
	press.setScenePos( from );
	item->mousePressEvent( &press );
	for ( int i = 1; i <= 20; ++i ) {
		QGraphicsSceneMouseEvent move( QEvent::GraphicsSceneMouseMove );
		move.setButtons( Qt::LeftButton );
		move.setModifiers( modifiers );
		move.setScenePos( from + QPointF( pixels * i / 20, down * i / 20 ) );
		item->mouseMoveEvent( &move );
	}
	QGraphicsSceneMouseEvent release( QEvent::GraphicsSceneMouseRelease );
	release.setButton( Qt::LeftButton );
	release.setModifiers( modifiers );
	item->mouseReleaseEvent( &release );
}



void TestWindow::select( Clip *clip, bool more )
{
	get()->timeline->itemSelected( view( clip ), more );
}



void TestWindow::pressDelete( Qt::KeyboardModifiers modifiers )
{
	QKeyEvent event( QEvent::KeyPress, Qt::Key_Delete, modifiers );
	get()->keyPressEvent( &event );
}



void TestWindow::selectSource( Source *source )
{
	QListWidget *list = get()->sourcePage->findChild<QListWidget*>( "sourceListWidget" );
	for ( int i = 0; i < list->count(); ++i ) {
		if ( ((SourceListItem*)list->item( i ))->getSource() == source ) {
			list->setCurrentRow( -1 );
			list->setCurrentRow( i );
		}
	}
}



bool TestWindow::load( const QString &file, bool backup )
{
	TopWindow *w = get();
	QString backupFile;
	w->loadingBackup = backup;
	if ( !w->loadProject( file, backupFile ) )
		return false;
	w->currentProjectFile = backup ? backupFile : file;
	if ( w->projectLoader ) {
		QStringList files;
		foreach ( Source *source, w->projectLoader->sourcesList )
			files << source->getFileName();
		foreach ( const QString &name, files ) {
			ThumbRequest request( name, 0 );
			request.thumb = QImage( 40, 30, QImage::Format_RGB32 );
			request.thumb.fill( Qt::red );
			w->thumbResultReady( request );
		}
	}
	QApplication::sendPostedEvents();
	return !w->projectLoader;
}
