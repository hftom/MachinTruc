#include <QDomDocument>
#include <QFont>

#include <QTemporaryFile>

#include "gui/projectfile.h"
#include "gui/xmlizer.h"
#include "gui/projectprofiledialog.h"
#include "gui/profiledialog.h"
#include "engine/filtercollection.h"
#include "vfx/glcustom.h"

#include "testproject.h"
#include "testutil.h"



namespace {

// what a filter becomes after being written in a project and read again
QSharedPointer<Filter> reload( QSharedPointer<Filter> f, bool audio, bool transition, bool &readError )
{
	QDomDocument document;
	QDomElement root = document.createElement( "Test" );
	document.appendChild( root );
	XMLizer::writeFilter( document, root, audio, f );

	QDomDocument back;
	back.setContent( document.toString() );
	QDomElement element = back.documentElement().firstChildElement();
	return XMLizer::readFilter( element, audio, readError, transition );
}

QSharedPointer<Filter> read( const QString &xml, bool audio = false )
{
	QDomDocument document;
	document.setContent( xml );
	QDomElement element = document.documentElement();
	bool readError = false;
	return XMLizer::readFilter( element, audio, readError );
}

// a file which exists, the only source of the projects
QString mediaName()
{
	static QTemporaryFile media( QDir::temp().filePath( "projecttest-XXXXXX.media" ) );
	if ( !media.isOpen() ) {
		media.open();
		media.write( "x" );
		media.flush();
	}
	return media.fileName();
}

// a clip of the media file, on a track
QString clipText( double position, double length, const QString &extra = QString(), const QString &name = QString() )
{
	return QString( "<Clip %1><Name>%2</Name><PosInTrack>%3</PosInTrack><StartTime>0</StartTime><Length>%4</Length></Clip>" )
		.arg( extra, name.isEmpty() ? mediaName() : name ).arg( position, 0, 'f', 0 ).arg( length, 0, 'f', 0 );
}

// a project file made of the given scenes, with a header which can be changed
struct ProjectText
{
	ProjectText( const QString &scenes, const QString &header = QString() ) {
		file.setFileTemplate( QDir::temp().filePath( "projecttest-XXXXXX.mct" ) );
		QString text = QString( "<MachinTruc width=\"640\" height=\"360\" sar=\"1\" fps=\"25\" interlace=\"0\" tff=\"1\""
			" samplerate=\"48000\" channels=\"2\" layout=\"3\" backup=\"\" %1>"
			"<Source type=\"0\"><Name>%2</Name><Size>1</Size></Source>%3</MachinTruc>" )
			.arg( header, mediaName(), scenes );
		file.open();
		file.write( text.toUtf8() );
		file.flush();
	}
	QTemporaryFile file;
};

// a value which is not the default one, empty if this type is not tested
QVariant otherValue( const Parameter *p )
{
	switch ( p->type ) {
		case Parameter::PDOUBLE:
		case Parameter::PINPUTDOUBLE: {
			double min = p->min.toDouble(), max = p->max.toDouble();
			return min + (max - min) * 0.371;
		}
		case Parameter::PINT:
			return p->value.toInt() < p->max.toInt() ? p->value.toInt() + 1 : p->min.toInt();
		case Parameter::PBOOL:
			return p->value.toInt() ? 0 : 1;
		case Parameter::PCHOICE:
		case Parameter::PGROUPCOMBO:
			return p->value.toInt() ? 0 : 1;
		case Parameter::PRGBCOLOR:
		case Parameter::PPICKCOLOR:
			return QColor( 12, 130, 250 );
		case Parameter::PRGBACOLOR:
			return QColor( 12, 130, 250, 77 );
		case Parameter::PCOLORWHEEL:
			return QColor::fromRgbF( 0.25, 0.5, 0.75 );
		case Parameter::PSTRING:
		case Parameter::PTEXTBLOCK:
			return QString::fromUtf8( "two lines, \"été\" <&>\nsecond one" );
		case Parameter::PLINETEXT:
			return QString::fromUtf8( "une ligne <&> été" );
		case Parameter::PFONT:
			return QFont().family();
		case Parameter::PFILECHOICE:
		case Parameter::PSRTFILE:
			return QString( "/some/where/file name.ext" );
		case Parameter::PCURVES:
			return QString( "0,0;0.5,0.7;1,1|0,0;1,1|0,0;1,1|0,0;1,1" );
		default:
			return QVariant();
	}
}

bool sameValue( const Parameter *a, const Parameter *b )
{
	switch ( a->type ) {
		case Parameter::PDOUBLE:
		case Parameter::PINPUTDOUBLE:
			return qFuzzyCompare( a->value.toDouble() + 1000, b->value.toDouble() + 1000 );
		case Parameter::PRGBCOLOR:
		case Parameter::PPICKCOLOR:
		case Parameter::PRGBACOLOR:
			return a->value.value<QColor>().rgba() == b->value.value<QColor>().rgba();
		case Parameter::PCOLORWHEEL: {
			QColor c = a->value.value<QColor>(), d = b->value.value<QColor>();
			return qAbs( c.redF() - d.redF() ) < 1e-3 && qAbs( c.greenF() - d.greenF() ) < 1e-3 && qAbs( c.blueF() - d.blueF() ) < 1e-3;
		}
		case Parameter::PANALYSIS:
		case Parameter::PSTATUS:
		case Parameter::PSHADEREDIT:
			return true;
		default:
			return a->value.toString() == b->value.toString();
	}
}

QString compare( QSharedPointer<Filter> a, QSharedPointer<Filter> b )
{
	if ( b.isNull() )
		return a->getIdentifier() + ": not read";
	if ( a->getPosition() != b->getPosition() || a->getLength() != b->getLength() || a->getPositionOffset() != b->getPositionOffset() )
		return a->getIdentifier() + ": position or length";
	QList<Parameter*> pa = a->getParameters(), pb = b->getParameters();
	if ( pa.count() != pb.count() )
		return a->getIdentifier() + ": number of parameters";
	for ( int i = 0; i < pa.count(); ++i ) {
		if ( !sameValue( pa[i], pb[i] ) )
			return a->getIdentifier() + "." + pa[i]->id + ": saved " + pa[i]->value.toString() + ", read " + pb[i]->value.toString();
	}
	return QString();
}

}



void TestProject::everyFilterIsSavedAndReadBack()
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	struct List { QList<FilterEntry> *entries; bool audio, transition; };
	const List lists[] = {
		{ &fc->videoFilters, false, false }, { &fc->sourceVideoFilters, false, false }, { &fc->videoTransitions, false, true },
		{ &fc->audioFilters, true, false }, { &fc->sourceAudioFilters, true, false }, { &fc->audioTransitions, true, true }
	};
	QStringList errors;
	for ( const List &list : lists ) {
		for ( int i = 0; i < list.entries->count(); ++i ) {
			QSharedPointer<Filter> f = (*list.entries)[i].create();
			f->setPosition( 1234567 );
			f->setLength( 7654321 );
			f->setPositionOffset( 40000 );
			foreach ( Parameter *p, f->getParameters() ) {
				QVariant v = otherValue( p );
				if ( v.isValid() )
					p->value = v;
			}
			bool readError = false;
			QString error = compare( f, reload( f, list.audio, list.transition, readError ) );
			if ( readError )
				error = f->getIdentifier() + ": read error";
			if ( !error.isEmpty() )
				errors << error;
		}
	}
	QVERIFY2( errors.isEmpty(), qPrintable( errors.join( "\n" ) ) );
}



void TestProject::animationIsSavedAndReadBack()
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLSaturation" );
	QVERIFY( !f.isNull() );
	f->setLength( 5e6 );
	Parameter *p = NULL;
	foreach ( Parameter *q, f->getParameters() ) {
		if ( q->keyframeable && q->type == Parameter::PDOUBLE )
			p = q;
	}
	QVERIFY( p );
	const int types[] = { AnimationKey::LINEAR, AnimationKey::CONSTANT, AnimationKey::CURVE, AnimationKey::EASEIN, AnimationKey::EASEOUT };
	for ( int i = 0; i < 5; ++i )
		p->graph.keys.append( AnimationKey( types[i], i / 4.0, 0.1 + i * 0.2 ) );

	bool readError = false;
	QSharedPointer<Filter> back = reload( f, false, false, readError );
	QVERIFY( !back.isNull() && !readError );
	QList<AnimationKey> keys = param( *back, p->id )->graph.keys;
	QCOMPARE( keys.count(), 5 );
	for ( int i = 0; i < 5; ++i ) {
		QCOMPARE( keys[i].keyType, types[i] );
		QVERIFY( qAbs( keys[i].x - i / 4.0 ) < 1e-9 );
		QVERIFY( qAbs( keys[i].y - (0.1 + i * 0.2) ) < 1e-9 );
	}
}



void TestProject::disabledEffectIsSavedAndReadBack()
{
	FilterCollection *fc = FilterCollection::getGlobalInstance();
	bool readError = false;
	for ( int audio = 0; audio < 2; ++audio ) {
		QSharedPointer<Filter> f = audio ? fc->createAudioFilter( "AudioVolume" ) : fc->createVideoFilter( "GLSaturation" );
		QVERIFY( !reload( f, audio, false, readError )->isBypassed() );
		f->setBypassed( true );
		QVERIFY( reload( f, audio, false, readError )->isBypassed() );
		QVERIFY( !readError );
	}
}



void TestProject::unknownAndMissingParameters()
{
	// a project from another version: unknown ones are ignored, missing ones keep their default
	QSharedPointer<Filter> f = read( "<VideoFilter><Name>GLChromaKey</Name><PosInTrack>0</PosInTrack><Length>1000000</Length>"
		"<Parameter name=\"gain\" type=\"double\" value=\"1.5\"/>"
		"<Parameter name=\"nothing\" type=\"double\" value=\"3\"/>"
		"<Parameter name=\"balance\" type=\"int\" value=\"3\"/>"
		"</VideoFilter>" );
	QVERIFY( !f.isNull() );
	QCOMPARE( param( *f, "gain" )->value.toDouble(), 1.5 );
	// wrong type
	QCOMPARE( param( *f, "balance" )->value.toDouble(), param( *f, "balance" )->defValue.toDouble() );
	QCOMPARE( param( *f, "spill" )->value.toDouble(), param( *f, "spill" )->defValue.toDouble() );
}



void TestProject::oldShapeAndSelectionColor()
{
	// shapes used to have a "rectangle" check box
	QSharedPointer<Filter> f = read( "<VideoFilter><Name>GLCut</Name>"
		"<Parameter name=\"shapeRectangle\" type=\"bool\" value=\"1\"/></VideoFilter>" );
	QVERIFY( !f.isNull() );
	QCOMPARE( param( *f, "shapeType" )->value.toInt(), 1 );

	// and the color of a selection used to be chosen on a color wheel
	Parameter *color = NULL;
	foreach ( Parameter *p, f->getParameters() ) {
		if ( p->type == Parameter::PPICKCOLOR )
			color = p;
	}
	QVERIFY( color );
	QString id = color->id;
	f = read( QString( "<VideoFilter><Name>GLCut</Name><Parameter name=\"%1\" type=\"colorwheel\""
		" hue=\"0.5\" saturation=\"1\" value=\"1\"/></VideoFilter>" ).arg( id ) );
	QCOMPARE( param( *f, id )->value.value<QColor>().name(), QString( "#00ffff" ) );
}



void TestProject::unknownFilterIsReported()
{
	QDomDocument document;
	document.setContent( QString( "<VideoFilter><Name>GLDoesNotExist</Name></VideoFilter>" ) );
	QDomElement element = document.documentElement();
	bool readError = false;
	QVERIFY( XMLizer::readFilter( element, false, readError ).isNull() );
	QVERIFY( readError );
}



void TestProject::headerNumbersMustBeNumbers()
{
	// nan passes the tests of a range: it is not smaller nor larger than anything
	const QStringList headers = QStringList() << "fps=\"nan\"" << "fps=\"inf\"" << "sar=\"nan\"";
	for ( const QString &header : headers ) {
		ProjectText t( "<Scene><Track0/></Scene>", header );
		ProjectFile project;
		QVERIFY2( !project.loadProject( t.file.fileName(), QList<Source*>() ), qPrintable( header ) );
	}
	ProjectText good( "<Scene><Track0/></Scene>" );
	ProjectFile project;
	QVERIFY( project.loadProject( good.file.fileName(), QList<Source*>() ) );
}



void TestProject::trackNumbersAreChecked()
{
	QString scene = QString( "<Scene><Track-1>%1</Track-1><Track999999999>%1</Track999999999><Track1000>%1</Track1000>"
		"<Track1>%1</Track1></Scene><Scene></Scene>" ).arg( clipText( 0, 5000000 ) );
	ProjectText p( scene );
	ProjectFile project;
	QVERIFY( project.loadProject( p.file.fileName(), QList<Source*>() ) );
	QVERIFY( project.readError );
	QCOMPARE( project.sceneList.count(), 2 );
	// only the valid one is read
	QCOMPARE( project.sceneList[0]->tracks.count(), 2 );
	QCOMPARE( project.sceneList[0]->tracks[1]->clipCount(), 1 );
	// a scene without a track gets one
	QCOMPARE( project.sceneList[1]->tracks.count(), 1 );
}



void TestProject::clipsWhichCannotBePlacedAreRefused()
{
	const QString bad[] = {
		"<Clip><Name>%1</Name><PosInTrack>nan</PosInTrack><StartTime>0</StartTime><Length>5000000</Length></Clip>",
		"<Clip><Name>%1</Name><PosInTrack>-5000000</PosInTrack><StartTime>0</StartTime><Length>5000000</Length></Clip>",
		"<Clip><Name>%1</Name><PosInTrack>0</PosInTrack><StartTime>inf</StartTime><Length>5000000</Length></Clip>",
		"<Clip><Name>%1</Name><PosInTrack>0</PosInTrack><StartTime>0</StartTime><Length>nan</Length></Clip>",
		"<Clip><Name>%1</Name><PosInTrack>0</PosInTrack><StartTime>0</StartTime><Length>-5000000</Length></Clip>",
		"<Clip><Name>%1</Name><PosInTrack>0</PosInTrack><StartTime>0</StartTime><Length>0</Length></Clip>",
	};
	for ( const QString &clip : bad ) {
		ProjectText p( "<Scene><Track0>" + QString( clip ).arg( mediaName() ) + "</Track0></Scene>" );
		ProjectFile project;
		QVERIFY2( project.loadProject( p.file.fileName(), QList<Source*>() ), qPrintable( clip ) );
		QVERIFY2( project.readError, qPrintable( clip ) );
		QCOMPARE( project.sceneList[0]->tracks[0]->clipCount(), 0 );
	}
	// the speed stays in what the menu allows, and not zero
	ProjectText speeds( "<Scene><Track0>" + clipText( 0, 5000000, "speed=\"nan\"" ) + clipText( 6000000, 5000000, "speed=\"1e300\"" )
		+ clipText( 12000000, 5000000, "speed=\"-1e-300\"" ) + "</Track0></Scene>" );
	ProjectFile project;
	QVERIFY( project.loadProject( speeds.file.fileName(), QList<Source*>() ) );
	Track *track = project.sceneList[0]->tracks[0];
	QCOMPARE( track->clipCount(), 3 );
	QCOMPARE( track->clipAt( 0 )->getSpeed(), 1.0 );
	QCOMPARE( track->clipAt( 1 )->getSpeed(), 10.0 );
	QCOMPARE( track->clipAt( 2 )->getSpeed(), -0.01 );
}



// a clip which goes faster and faster, forward and reversed: what is written is what comes back
void TestProject::speedCurveIsSavedAndReadBack()
{
	const QString keys = "<SpeedKeys><Key time=\"0\" speed=\"0.5\"/><Key time=\"2000000\" speed=\"3\"/><Key time=\"5000000\" speed=\"1.25\"/></SpeedKeys>";
	auto clipWith = [&]( double position, const QString &speed, const QString &more ) {
		QString c = clipText( position, 8000000, "speed=\"" + speed + "\"" );
		return c.replace( "</Clip>", more + "</Clip>" );
	};
	ProjectText p( "<Scene><Track0>" + clipWith( 0, "1", keys ).replace( "<Clip ", "<Clip speedBlend=\"1\" speedFlow=\"1\" " ) + clipWith( 9000000, "-1", keys ) + clipWith( 18000000, "2", QString() )
		// a curve which makes no sense is not one: speed of the clip is all there is
		+ clipWith( 27000000, "1", "<SpeedKeys><Key time=\"0\" speed=\"-3\"/><Key time=\"1000000\" speed=\"nan\"/></SpeedKeys>" )
		+ "</Track0></Scene>" );
	ProjectFile project;
	QVERIFY( project.loadProject( p.file.fileName(), QList<Source*>() ) );
	Track *track = project.sceneList[0]->tracks[0];
	QCOMPARE( track->clipCount(), 4 );
	auto checkRamp = [&]( Clip *c, double sign ) {
		QCOMPARE( c->getSpeed(), sign );
		QVERIFY( !c->getTimeMap().isConstant() );
		QList<TimeMap::Key> k = c->getTimeMap().keyList();
		QCOMPARE( k.count(), 3 );
		QCOMPARE( k[1].time, 2000000.0 );
		QCOMPARE( k[1].speed, 3.0 );
		QCOMPARE( k[2].speed, 1.25 );
	};
	checkRamp( track->clipAt( 0 ), 1.0 );
	checkRamp( track->clipAt( 1 ), -1.0 );
	QVERIFY( track->clipAt( 0 )->speedBlend() );
	QVERIFY( track->clipAt( 0 )->speedFlow() );
	QVERIFY( !track->clipAt( 1 )->speedBlend() );
	QVERIFY( !track->clipAt( 1 )->speedFlow() );
	QVERIFY( track->clipAt( 2 )->getTimeMap().isConstant() );
	QCOMPARE( track->clipAt( 2 )->getSpeed(), 2.0 );
	QVERIFY( track->clipAt( 3 )->getTimeMap().isConstant() );

	// written, then read again
	QDomDocument document;
	QDomElement root = document.createElement( "Test" );
	document.appendChild( root );
	for ( int i = 0; i < 3; ++i )
		XMLizer::writeClip( document, root, track->clipAt( i ) );
	QString text = document.toString();
	QVERIFY( text.contains( "SpeedKeys" ) );
	QCOMPARE( text.count( "<SpeedKeys>" ), 2 );
	for ( int i = 0; i < 2; ++i ) {
		Clip *c = track->clipAt( i );
		QDomDocument one;
		QDomElement r = one.createElement( "Test" );
		one.appendChild( r );
		XMLizer::writeClip( one, r, c );
		QDomDocument back;
		back.setContent( one.toString() );
		QDomElement element = back.documentElement().firstChildElement();
		bool readError = false;
		QList<Source*> sources = project.sourcesList;
		QList<Source*> builtin;
		Clip *copy = XMLizer::readClip( element, &sources, &builtin, project.sceneList[0], readError );
		QVERIFY( copy && !readError );
		QVERIFY( copy->getTimeMap() == c->getTimeMap() );
		QCOMPARE( copy->speedBlend(), c->speedBlend() );
		QCOMPARE( copy->speedFlow(), c->speedFlow() );
		QCOMPARE( copy->getSpeed(), c->getSpeed() );
		QCOMPARE( copy->start(), c->start() );
		QCOMPARE( copy->length(), c->length() );
		delete copy;
	}
}



void TestProject::timelinesShowingThemselvesAreBroken()
{
	// a shows b which shows a, and c shows itself: reading them used to go on for ever
	auto scene = [&]( const QString &id, const QString &shows ) {
		return QString( "<Scene id=\"%1\"><Track0>%2%3</Track0></Scene>" )
			.arg( id, clipText( 0, 5000000 ), clipText( 6000000, 5000000, QString(), "timeline:" + shows ) );
	};
	ProjectText p( scene( "a", "b" ) + scene( "b", "a" ) + scene( "c", "c" ) + scene( "d", "a" ) );
	ProjectFile project;
	QVERIFY( project.loadProject( p.file.fileName(), QList<Source*>() ) );
	QVERIFY( project.readError );
	QCOMPARE( project.sceneList.count(), 4 );
	Scene *a = project.sceneList[0], *b = project.sceneList[1], *c = project.sceneList[2], *d = project.sceneList[3];
	// the clip which closes the loop is the one removed
	QCOMPARE( a->tracks[0]->clipCount(), 2 );
	QCOMPARE( b->tracks[0]->clipCount(), 1 );
	QCOMPARE( c->tracks[0]->clipCount(), 1 );
	// what does not make a loop is kept
	QCOMPARE( d->tracks[0]->clipCount(), 2 );
	QVERIFY( a->shows( b ) );
	QVERIFY( !b->shows( a ) );
	QVERIFY( !c->shows( c ) );
	QVERIFY( d->shows( a ) && d->shows( b ) );
}



void TestProject::duplicateTimelineIdsAreMadeDifferent()
{
	ProjectText p( "<Scene id=\"same\"><Track0/></Scene><Scene id=\"same\"><Track0/></Scene>" );
	ProjectFile project;
	QVERIFY( project.loadProject( p.file.fileName(), QList<Source*>() ) );
	QVERIFY( project.readError );
	QCOMPARE( project.sceneList.count(), 2 );
	QVERIFY( project.sceneList[0]->id() != project.sceneList[1]->id() );
	QVERIFY( project.sceneList[0]->source()->getFileName() != project.sceneList[1]->source()->getFileName() );
}



// the shader of a Custom effect is in the project: it does not come back as the default one when the collection lacks it
void TestProject::customShaderIsKeptByTheProject()
{
	QSharedPointer<Filter> f = FilterCollection::getGlobalInstance()->createVideoFilter( "GLCustom" );
	QVERIFY( !f.isNull() );
	GLCustom *custom = (GLCustom*)f.data();
	const QString shader = "//NAME: A shader which is in no collection 7431\n//PARAM:gain:Gain:float:1.0:0.0:2.0:TRUE\nvec4 FUNCNAME( vec2 tc ) { return INPUT( tc ) * PREFIX(gain); }\n";
	custom->getParameters().first()->value = shader;
	custom->setCustomParams( shader );
	bool readError = false;
	QSharedPointer<Filter> back = reload( f, false, false, readError );
	QVERIFY( !readError );
	QVERIFY( !back.isNull() );
	GLCustom *other = (GLCustom*)back.data();
	QCOMPARE( other->shaderText(), shader );
	// and its parameters are there
	bool gain = false;
	foreach ( Parameter *p, other->getParameters() )
		gain = gain || p->id == "gain";
	QVERIFY( gain );
}



// a portrait size with the ratio of a landscape one gives pixels which the loading refuses: the project could not be opened again
void TestProject::profileDialogKeepsAPixelShapeWhichLoads()
{
	Profile start;
	start.setVideoWidth( 1920 );
	start.setVideoHeight( 1080 );
	start.setVideoSAR( 1 );
	start.setVideoFrameRate( 25 );
	ProjectProfileDialog dialog( NULL, start, WARNNO );
	dialog.widthSpinBox->setValue( 1080 );
	dialog.heightSpinBox->setValue( 1920 );
	dialog.ratioCombo->setCurrentIndex( 0 );  // 16:9
	Profile p = dialog.getCurrentProfile();
	QVERIFY( p.getVideoSAR() >= MINPROJECTSAR && p.getVideoSAR() < MAXPROJECTSAR );
	QCOMPARE( p.getVideoWidth(), 1080 );
	QCOMPARE( p.getVideoHeight(), 1920 );
	// a usual one is left alone
	dialog.widthSpinBox->setValue( 1280 );
	dialog.heightSpinBox->setValue( 720 );
	dialog.ratioCombo->setCurrentIndex( 0 );
	QVERIFY( qAbs( dialog.getCurrentProfile().getVideoSAR() - 1.0 ) < 1e-9 );
	dialog.widthSpinBox->setValue( 720 );
	dialog.heightSpinBox->setValue( 576 );
	dialog.ratioCombo->setCurrentIndex( 0 );
	QVERIFY( qAbs( dialog.getCurrentProfile().getVideoSAR() - 576.0 * 16.0 / 9.0 / 720.0 ) < 1e-9 );
}



// the profile of a project which no preset has is not replaced by a preset when OK is clicked
void TestProject::profileDialogKeepsWhatNoPresetHas()
{
	Profile start;
	start.setVideoWidth( 1920 );
	start.setVideoHeight( 1080 );
	start.setVideoSAR( 1.0667 );
	start.setVideoFrameRate( 23.0 );
	start.setVideoFrameDuration( MICROSECOND / 23.0 );
	ProjectProfileDialog dialog( NULL, start, WARNNO );
	Profile p = dialog.getCurrentProfile();
	QVERIFY( qAbs( p.getVideoFrameRate() - 23.0 ) < 1e-6 );
	QVERIFY( qAbs( p.getVideoSAR() - 1.0667 ) < 1e-9 );
	// a size which is changed does not keep the shape of the pixels
	dialog.widthSpinBox->setValue( 1280 );
	QVERIFY( qAbs( dialog.getCurrentProfile().getVideoSAR() - 1.0 ) < 1e-9 );
	// and a preset of the cadence is still taken
	dialog.framerateCombo->setCurrentIndex( 2 );
	QVERIFY( qAbs( dialog.getCurrentProfile().getVideoFrameRate() - 25.0 ) < 1e-9 );
}



// what the file says is a choice of the list, so OK does not take the first one for a change of the user
void TestProject::sourcePropertiesKeepWhatTheFileSays()
{
	Profile file;
	file.setHasVideo( true );
	file.setVideoWidth( 640 );
	file.setVideoHeight( 360 );
	file.setVideoFrameRate( 25 );
	file.setVideoColorSpace( Profile::SPC_SRGB );
	file.setVideoColorPrimaries( Profile::PRI_SRGB );
	file.setVideoGammaCurve( Profile::GAMMA_SRGB );
	Source source( InputBase::FFMPEG, "/no/such/file.mp4", file );
	ProfileDialog dialog( NULL, &source );
	Profile values;
	// nothing was touched: no override
	QCOMPARE( dialog.overrides( values ), 0 );
}
