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
	// the path without the extension of a video file, which the format gives its own
	static QString withoutExtension( const QString &path );
	// files which must not be written over
	void setSourceFiles( const QStringList &files ) { sourceFiles = files; }
	bool isSourceFile( const QString &file ) const;
	// the zone marked on the timeline, chosen when there is one
	void setZone( double start, double end );
	
public slots:
	void timelineReady();
	// the playback has come to the end of the timeline
	void timelineEnded();
	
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
	QString timeText( double pts ) const;
	// the choices of the last export
	void saveChoices();
	void restoreChoices();
	// stops the encoder
	void abortRender();
	// after the encoder has stopped: tells the result, or removes what is left
	// of the file. False if the export failed.
	bool conclude();
	// only a file, never a device
	void removeOutput();

	double playheadPts;
	double encodeStartPts;
	double encodeLength;
	double timelineLength;
	// none if zoneEnd <= zoneStart
	double zoneStart, zoneEnd;
	Profile profile;
	bool encoderRunning;
	bool cancelled;
	QString outputFile;
	OutputFF *out;
	QStringList sourceFiles;
	QElapsedTimer eta;
	
signals:
	void renderStarted( double startPts, QSize out );
	void renderFinished( double pts );
	void showFrame( Frame* );
};

#endif // RENDERINGDIALOG_H
