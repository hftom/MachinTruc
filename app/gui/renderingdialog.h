#ifndef RENDERINGDIALOG_H
#define RENDERINGDIALOG_H

#include <QElapsedTimer>

#include "output/output_ff.h"
#include "ui_render.h"



class RenderingDialog : public QDialog, protected Ui::RenderDialog
{
	Q_OBJECT
public:
	RenderingDialog( QWidget *parent, Profile p, double playhead,
		double sceneLen, MQueue<Frame*> *af, MQueue<Frame*> *vf );
	~RenderingDialog();
	// files which must not be written over
	void setSourceFiles( const QStringList &files ) { sourceFiles = files; }
	bool isSourceFile( const QString &file ) const;
	
public slots:
	void timelineReady();
	
private slots:
	void openFile();
	void startRender();
	void canceled();
	void done( int r );
	void outputFinished();
	void frameEncoded( Frame *f );
	
	void heightChanged(int val);
	void videoCodecSelected(int id);
	void rateModeChanged( int mode );
	
private:
	void enableUI( bool b );
	// the choices of the last export
	void saveChoices();
	void restoreChoices();

	double playheadPts;
	double encodeStartPts;
	double encodeLength;
	double timelineLength;
	Profile profile;
	bool encoderRunning;
	OutputFF *out;
	QStringList sourceFiles;
	QElapsedTimer eta;
	
signals:
	void renderStarted( double startPts, QSize out );
	void renderFinished( double pts );
	void showFrame( Frame* );
};

#endif // RENDERINGDIALOG_H
