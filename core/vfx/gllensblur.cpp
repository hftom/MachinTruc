#include <math.h>

#include <epoxy/gl.h>
#include <movit/effect_chain.h>

#include "vfx/gllensblur.h"

// pixels: beyond, the convolution costs too much for playing
#define MAXLENSRADIUS 128



std::string LensExpandEffect::output_fragment_shader()
{
	std::string define = reverse ? "#define INVERSE 1\n" : "#define INVERSE 0\n";
	return define + GLFilter::getShader("lens_expand.frag");
}



LensMarginEffect::LensMarginEffect( int outputWidth, int outputHeight, int sx, int sy )
	: width( outputWidth ),
	height( outputHeight ),
	shiftX( sx ),
	shiftY( sy )
{
	register_vec2( "scale", scale );
	register_vec2( "offset", offset );
	register_vec2( "first", first );
	register_vec2( "last", last );
}



void LensMarginEffect::get_output_size( unsigned *w, unsigned *h, unsigned *virtualWidth, unsigned *virtualHeight ) const
{
	*w = *virtualWidth = width;
	*h = *virtualHeight = height;
}



void LensMarginEffect::inform_input_size( unsigned, unsigned w, unsigned h )
{
	scale[0] = (float)width / w;
	scale[1] = (float)height / h;
	offset[0] = (float)shiftX / w;
	offset[1] = (float)shiftY / h;
	// centers of the outermost pixels
	first[0] = 0.5f / w;
	first[1] = 0.5f / h;
	last[0] = 1.0f - first[0];
	last[1] = 1.0f - first[1];
}



LensBlurEffect::LensBlurEffect( int width, int height, int maxRadius, int factor )
	: reduction( factor ),
	radius( 0 ), blades( 0 ), angle( 0 ),
	drawnRadius( -1 ), drawnBlades( 0 ), drawnAngle( 0 ),
	expand( new LensExpandEffect( false ) ),
	compress( new LensExpandEffect( true ) ),
	down( NULL ), up( NULL ),
	inChain( false )
{
	// what the convolution works on
	int w = ( width + factor - 1 ) / factor, h = ( height + factor - 1 ) / factor;
	kernelRadius = ( maxRadius + factor - 1 ) / factor;
	if ( factor > 1 ) {
		down = new movit::ResizeEffect;
		down->set_int( "width", w );
		down->set_int( "height", h );
		up = new VirtualSizeEffect( width, height );
	}
	// The result of the convolution is off by kernelRadius, rightwards and
	// downwards: the margin, right and bottom, makes room for it.
	grow = new LensMarginEffect( w + kernelRadius, h + kernelRadius, 0, -kernelRadius );
	crop = new LensMarginEffect( w, h, kernelRadius, 0 );
	convolution = new FFTConvolutionEffect( w + kernelRadius, h + kernelRadius, 2 * kernelRadius + 1, 2 * kernelRadius + 1 );
	updateKernel();
}



LensBlurEffect::~LensBlurEffect()
{
	if ( !inChain ) {
		delete expand;
		delete compress;
		delete grow;
		delete crop;
		delete convolution;
		delete down;
		delete up;
	}
}



void LensBlurEffect::rewrite_graph( EffectChain *graph, Node *self )
{
	// The convolution cuts all the outputs of what is before it, so it only
	// reads from the margin, never from the input, which selections read too.
	Node *expandNode = graph->add_node( expand );
	Node *growNode = graph->add_node( grow );
	Node *convolutionNode = graph->add_node( convolution );
	Node *cropNode = graph->add_node( crop );
	Node *compressNode = graph->add_node( compress );
	if ( down ) {
		Node *downNode = graph->add_node( down );
		Node *upNode = graph->add_node( up );
		graph->connect_nodes( expandNode, downNode );
		graph->connect_nodes( downNode, growNode );
		graph->connect_nodes( cropNode, upNode );
		graph->connect_nodes( upNode, compressNode );
	}
	else {
		graph->connect_nodes( expandNode, growNode );
		graph->connect_nodes( cropNode, compressNode );
	}
	graph->connect_nodes( growNode, convolutionNode );
	graph->connect_nodes( convolutionNode, cropNode );
	graph->replace_receiver( self, expandNode );
	graph->replace_sender( self, compressNode );
	// the boosted highlights next to dark pixels are too much for the half
	// floats the chain computes with otherwise
	graph->set_intermediate_format( GL_RGBA32F );
	self->disabled = true;
	inChain = true;
}



bool LensBlurEffect::set_float( const std::string &key, float value )
{
	if ( key == "amount" )
		return expand->set_float( "amount", value ) && compress->set_float( "amount", value );
	if ( key == "radius" )
		radius = value / reduction;
	else if ( key == "blades" )
		blades = value;
	else if ( key == "angle" )
		angle = value;
	else if ( key == "update" )
		updateKernel();
	else
		return false;
	return true;
}



void LensBlurEffect::updateKernel()
{
	if ( radius == drawnRadius && blades == drawnBlades && angle == drawnAngle )
		return;
	drawnRadius = radius;
	drawnBlades = blades;
	drawnAngle = angle;
	kernel = aperture( kernelRadius, radius, (int)blades, angle );
	convolution->set_convolution_kernel( kernel.data() );
}



double LensBlurEffect::reachOfCorners( int blades )
{
	// a polygon of the same area as the disc looks as large
	if ( blades < 3 )
		return 1;
	double half = M_PI / blades;
	return sqrt( M_PI / (blades * sin( half ) * cos( half )) );
}



std::vector<float> LensBlurEffect::aperture( int size, float radius, int blades, float angle )
{
	const int side = 2 * size + 1, samples = 4;
	std::vector<float> k( side * side, 0 );
	double corners = reachOfCorners( blades );
	// the edge of the shape is half a pixel beyond the radius: one pixel at 0
	double outer = qMin( (qMax( (double)radius, 0.0 ) + 0.5) * corners, size + 0.5 );
	double step = blades > 2 ? 2 * M_PI / blades : 0;
	double apothem = step > 0 ? outer * cos( step / 2 ) : outer;
	const double halfDiagonal = 0.71;
	double sum = 0;
	int reach = qMin( size, (int)ceil( outer ) );
	for ( int y = -reach; y <= reach; ++y ) {
		for ( int x = -reach; x <= reach; ++x ) {
			double distance = sqrt( (double)x * x + (double)y * y );
			float v = 0;
			// only the pixels the edge may cross are sampled
			if ( distance + halfDiagonal <= apothem )
				v = 1;
			else if ( distance - halfDiagonal < outer ) {
				int inside = 0;
				for ( int sy = 0; sy < samples; ++sy ) {
					double dy = y + (sy + 0.5) / samples - 0.5;
					for ( int sx = 0; sx < samples; ++sx ) {
						double dx = x + (sx + 0.5) / samples - 0.5;
						double limit = outer;
						if ( step > 0 ) {
							double a = fmod( atan2( dy, dx ) - angle + 8 * M_PI, step ) - step / 2;
							limit = apothem / cos( a );
						}
						inside += dx * dx + dy * dy <= limit * limit;
					}
				}
				v = (float)inside / (samples * samples);
			}
			k[(y + size) * side + x + size] = v;
			sum += v;
		}
	}
	if ( sum <= 0 ) {
		k[size * side + size] = 1;
		sum = 1;
	}
	for ( float &v : k )
		v /= sum;
	return k;
}



GLLensBlur::GLLensBlur( QString id, QString name ) : GLMask( id, name ),
	width( 1280 ),
	height( 720 ),
	factor( 1 )
{
	amount = addParameter( "amount", tr("Radius:"), Parameter::PDOUBLE, 1.2, 0.0, 5.0, true, "%" );
	blades = addParameter( "blades", tr("Aperture:"), Parameter::PCHOICE, 0, 0,
		QStringList() << tr("Round") << tr("5 blades") << tr("6 blades") << tr("8 blades"), false );
	angle = addParameter( "angle", tr("Aperture angle:"), Parameter::PDOUBLE, 0.0, -180.0, 180.0, true );
	angle->dependsOn = "blades";
	angle->shownFor << 1 << 2 << 3;
	highlights = addParameter( "highlights", tr("Highlights:"), Parameter::PDOUBLE, 0.7, 0.0, 1.0, true );

	GLMask::setParameters();
}



int GLLensBlur::kernelRadius()
{
	// the largest of an animation, so that the chain stays the same during it
	double largest = amount->value.toDouble();
	if ( amount->graph.keys.count() ) {
		largest = 0;
		for ( int i = 0; i < amount->graph.keys.count(); ++i )
			largest = qMax( largest, amount->getUnnormalizedKeyValue( i ) );
	}
	// the corners of a polygon reach further than its radius
	const int count[4] = { 0, 5, 6, 8 };
	double pixels = width * largest / 100.0 * LensBlurEffect::reachOfCorners( count[qBound( 0, getParamValue( blades ).toInt(), 3 )] );
	// a few sizes only, changing it rebuilds the chain
	int size = 8;
	while ( size < MAXLENSRADIUS && size < pixels )
		size = size & (size - 1) ? size / 3 * 4 : size / 2 * 3;  // 8, 12, 16, 24...
	return size;
}



double GLLensBlur::radiusInPixels( double pts )
{
	const int count[4] = { 0, 5, 6, 8 };
	return width * getParamValue( amount, pts ).toDouble() / 100.0
		* LensBlurEffect::reachOfCorners( count[qBound( 0, getParamValue( blades ).toInt(), 3 )] );
}



int GLLensBlur::reduction( double pts )
{
	// A large blur has nothing fine to keep: it is made on a smaller picture, where the convolution costs
	// as many times less as the square of the reduction. The aperture stays at least a few pixels wide there.
	const double smallest = 5;
	double pixels = qMin( radiusInPixels( pts ), (double)MAXLENSRADIUS );
	int factor = 1;
	while ( factor < 4 && pixels / ( factor * 2 ) >= smallest )
		factor *= 2;
	return factor;
}



QString GLLensBlur::getDescriptor( double pts, Frame *src, Profile *p )
{
	// the passes are made for a size of image
	if ( src ) {
		width = src->glWidth;
		height = src->glHeight;
	}
	factor = reduction( pts );
	return QString("%1 %2 %3 %4 %5 %6").arg( getIdentifier() ).arg( width ).arg( height ).arg( kernelRadius() ).arg( factor )
		.arg( GLMask::getMaskDescriptor(pts, src, p) );
}



bool GLLensBlur::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	double radius = qMin( src->glWidth * getParamValue( amount, pts ).toDouble() / 100.0, (double)MAXLENSRADIUS );
	int choice = getParamValue( blades ).toInt();
	const int count[4] = { 0, 5, 6, 8 };
	// perceptually even: 0 does nothing, 1 gives fifty times the energy to white
	double boost = 1.0 - pow( 0.02, getParamValue( highlights, pts ).toDouble() );

	bool ok = el.at(0)->set_float( "amount", boost )
		&& el.at(0)->set_float( "radius", radius )
		&& el.at(0)->set_float( "blades", count[qBound( 0, choice, 3 )] )
		&& el.at(0)->set_float( "angle", getParamValue( angle, pts ).toDouble() * M_PI / 180.0 )
		&& el.at(0)->set_float( "update", 0 );
	ok &= GLMask::processMask(el, pts, src, p);

	return ok;
}



QList<Effect*> GLLensBlur::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new PseudoEffect( this, new LensBlurEffect( width, height, kernelRadius(), factor ) ) );
	return list;
}
