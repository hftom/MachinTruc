#include "vfx/glhanddrawing.h"



// The picture gives, on one side the lines: structure tensor (which way the edges
// go), difference of gaussians across them, smoothing along them; on the other side
// a picture smoothed without crossing the edges. The last pass draws with both.
void HandDrawingEffect::rewrite_graph( EffectChain *graph, Node *self )
{
	assert( self->incoming_links.size() == 1 );
	Node *input = self->incoming_links[0];

	Node *gamma = graph->add_node( new HandDrawingGamma );
	graph->replace_receiver( self, gamma );

	Node *tensor = graph->add_node( new HandDrawingPass( "hand_tensor.frag", 1 ) );
	graph->connect_nodes( gamma, tensor );
	Node *blurred = graph->add_node( new HandDrawingBlur( false ) );
	graph->connect_nodes( tensor, blurred );
	Node *blurred2 = graph->add_node( new HandDrawingBlur( true ) );
	graph->connect_nodes( blurred, blurred2 );

	Node *dogNode = graph->add_node( dog );
	graph->connect_nodes( gamma, dogNode );
	graph->connect_nodes( blurred2, dogNode );
	Node *flowNode = graph->add_node( flow );
	graph->connect_nodes( dogNode, flowNode );
	graph->connect_nodes( blurred2, flowNode );

	Node *smooth = gamma;
	for ( int i = 0; i < 6; ++i ) {
		Node *next = graph->add_node( new HandDrawingSmooth( i & 1 ) );
		graph->connect_nodes( smooth, next );
		graph->connect_nodes( blurred2, next );
		smooth = next;
	}

	Node *drawNode = graph->add_node( draw );
	graph->connect_nodes( gamma, drawNode );
	graph->connect_nodes( smooth, drawNode );
	graph->connect_nodes( flowNode, drawNode );
	graph->replace_sender( self, drawNode );

	self->disabled = true;
}



GLHandDrawing::GLHandDrawing( QString id, QString name ) : GLFilter( id, name )
{
	detail = addParameter( "detail", tr("Sketching:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	lineWidth = addParameter( "lineWidth", tr("Line width:"), Parameter::PDOUBLE, 1.0, 0.4, 3.0, false );
	lines = addParameter( "lines", tr("Lines:"), Parameter::PDOUBLE, 1.0, 0.0, 2.0, true );
	color = addParameter( "color", tr("Color:"), Parameter::PDOUBLE, 1.0, 0.0, 2.0, true );
	paper = addParameter( "paper", tr("Paper:"), Parameter::PDOUBLE, 1.0, 0.0, 2.0, true );
}



GLHandDrawing::~GLHandDrawing()
{
}



bool GLHandDrawing::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( src );
	Q_UNUSED( p )
	Effect *e = el[0];
	double d = getParamValue( detail, pts ).toDouble();
	// sketched lines come from a finer difference of gaussians
	float width = getParamValue( lineWidth ).toDouble() * (1.0 - d * 2.0 / 9.0);
	return e->set_float( "width", width )
		&& e->set_float( "detail", d )
		&& e->set_float( "lines", getParamValue( lines, pts ).toFloat() )
		&& e->set_float( "color", getParamValue( color, pts ).toFloat() )
		&& e->set_float( "paper", getParamValue( paper, pts ).toFloat() );
}



QList<Effect*> GLHandDrawing::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new HandDrawingEffect() );
	return list;
}
