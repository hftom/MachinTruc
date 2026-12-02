#ifndef CUBELUT_H
#define CUBELUT_H

#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QVector>



// A 3D color look-up table. Input and output values are Rec.709 encoded.
class CubeLut
{
public:
	// id is either "builtin:name" or the path of a .cube file.
	// Returns a null pointer if the table can not be loaded.
	static QSharedPointer<CubeLut> load( const QString &id );
	static QStringList builtinIds();

	int size;
	float domainMin[3], domainMax[3];
	// size^3 RGB triplets, red varying fastest
	QVector<float> data;

private:
	CubeLut();
	bool readFile( const QString &path );
	bool makeBuiltin( const QString &id );
};

#endif // CUBELUT_H
