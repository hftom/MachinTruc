#ifndef ASK_H
#define ASK_H

#include <QMessageBox>
#include <QAbstractButton>
#include <QCoreApplication>



// A question with the buttons in the language of the program. The platform theme gives the text of the
// standard buttons, which is the english one when it has no translation for the program (the theme of KDE).
inline QMessageBox::StandardButton ask( QWidget *parent, const QString &title, const QString &text,
	QMessageBox::StandardButtons buttons = QMessageBox::Yes | QMessageBox::No, QMessageBox::StandardButton defaultButton = QMessageBox::NoButton )
{
	QMessageBox box( QMessageBox::Question, title, text, buttons, parent );
	box.setDefaultButton( defaultButton );
	if ( QAbstractButton *b = box.button( QMessageBox::Yes ) )
		b->setText( QCoreApplication::translate( "Buttons", "Yes" ) );
	if ( QAbstractButton *b = box.button( QMessageBox::No ) )
		b->setText( QCoreApplication::translate( "Buttons", "No" ) );
	if ( QAbstractButton *b = box.button( QMessageBox::Cancel ) )
		b->setText( QCoreApplication::translate( "Buttons", "Cancel" ) );
	return static_cast<QMessageBox::StandardButton>( box.exec() );
}

#endif // ASK_H
