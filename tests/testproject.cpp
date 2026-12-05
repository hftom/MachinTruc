#include <QDomDocument>
#include <QFont>

#include "gui/xmlizer.h"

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
