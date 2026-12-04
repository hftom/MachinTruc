#ifndef SOURCELISTWIDGET_H
#define SOURCELISTWIDGET_H

#include <algorithm>

#include <QListWidget>
#include <QMouseEvent>
#include <QDrag>
#include <QDebug>

#include "mimetypes.h"



class SourceListWidget : public QListWidget
{
	Q_OBJECT
public:
	SourceListWidget( QWidget *parent ) : QListWidget( parent ), type("source") {
		setSelectionMode(QAbstractItemView::ExtendedSelection);
	}
	
	void setType(QString t) {
		type = t;
		setSelectionMode(QAbstractItemView::SingleSelection);
	}
	
protected:
	void mousePressEvent( QMouseEvent *event ) {
		if ( event->button() == Qt::LeftButton ) {
			dragStartPosition = event->pos();
		}
		QListWidget::mousePressEvent( event );
	}
	
	void mouseMoveEvent( QMouseEvent *event ) {
		QListWidgetItem *it = itemAt( dragStartPosition );
		if ( !(event->buttons() & Qt::LeftButton) || !it )
			return;
		if ( (event->pos() - dragStartPosition).manhattanLength() < 20 )
			return;
		QDrag *drag = new QDrag( this );
		QMimeData *mimeData = new QMimeData();
		QByteArray encodedData;
		// the whole selection when one of its sources is dragged, in the order of the list
		QList<int> rows;
		if ( it->isSelected() ) {
			foreach ( QListWidgetItem *selected, selectedItems() )
				rows.append( row( selected ) );
			std::sort( rows.begin(), rows.end() );
		}
		else
			rows.append( row( it ) );
		QStringList numbers;
		foreach ( int r, rows )
			numbers.append( QString::number( r ) );
				encodedData.append( (numbers.join( "," ) + " ").toLatin1() );
				encodedData.append( type.toLatin1() );
		mimeData->setData( MIMETYPESOURCE, encodedData );
		drag->setMimeData(mimeData);
		//drag->setPixmap( QPixmap(":/images/icons/sound.png") );
		drag->exec();
	}
	
private:
	QPoint dragStartPosition;
	QString type;
};

#endif // SOURCELISTWIDGET_H
