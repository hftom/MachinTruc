#ifndef ADDTRANSITIONDIALOG_H
#define ADDTRANSITIONDIALOG_H

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>



// What the transition between two clips is made of: its types, video and sound, and its length. The last choice is kept
// when it is asked.
class AddTransitionDialog : public QDialog
{
	Q_OBJECT
public:
	AddTransitionDialog( QWidget *parent, int cuts );

	// names, as in the lists of the transitions
	QString videoName() const { return videoCombo->currentText(); }
	QString audioName() const { return audioCombo->currentText(); }
	// in microseconds
	double length() const { return lengthSpin->value() * 1000000.0; }
	// Made by overlapping: the clips which follow move earlier. Else the clips are made longer, with the media beyond the cut.
	bool overlap() const { return methodCombo->currentIndex() == 1; }
	// with it, what follows on the other tracks moves too
	bool allTracks() const { return overlap() && allTracksCheck->isChecked(); }

	// to show the types and the length of a transition which is there already, by the names of the lists
	void setCurrent( const QString &video, const QString &audio, double seconds );
	// the length at the start, in seconds
	static double defaultSeconds();

public slots:
	void accept();

private:
	QComboBox *videoCombo, *audioCombo;
	QDoubleSpinBox *lengthSpin;
	QComboBox *methodCombo;
	QCheckBox *allTracksCheck;
	QCheckBox *remember;
};

#endif // ADDTRANSITIONDIALOG_H
