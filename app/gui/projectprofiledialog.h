#ifndef PROJECTPROFILEDIALOG_H
#define PROJECTPROFILEDIALOG_H

#include <QTime>

#include "engine/profile.h"

#include "ui_projectprofile.h"

#define WARNNEWCLIP 0
#define WARNNO 1
#define WARNCHANGE 2



class ProjectProfileDialog : public QDialog, protected Ui::ProjectProfileDlg
{
	Q_OBJECT
public:
	ProjectProfileDialog( QWidget *parent, Profile &p, int warn );
	Profile getCurrentProfile();
	
private:
	int originalWidth = 0, originalHeight = 0;
	double originalSar = 1.0, customFps = 25.0;

private slots:
	void presetChanged( int index );
	void done( int r );

};
#endif // PROJECTPROFILEDIALOG_H
