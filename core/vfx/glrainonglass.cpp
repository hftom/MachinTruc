#include <movit/effect_chain.h>

#include "vfx/glrainonglass.h"



MyRainOnGlassCore::MyRainOnGlassCore()
	: iwidth( 1 ),
	iheight( 1 ),
	time( 0 ),
	amount( 0.6 ),
	dropsize( 1 ),
	speed( 1 ),
	fallspeed( 1 ),
	runs( 0.3 ),
	refraction( 0.6 ),
	trails( 0.6 ),
	droplets( 0.3 ),
	tint( 0.15 )
{
	register_float( "time", &time );
	register_float( "amount", &amount );
	register_float( "dropsize", &dropsize );
	register_float( "speed", &speed );
	register_float( "fallspeed", &fallspeed );
	register_float( "runs", &runs );
	register_float( "refraction", &refraction );
	register_float( "trails", &trails );
	register_float( "droplets", &droplets );
	register_float( "tint", &tint );
}



MyRainOnGlassEffect::MyRainOnGlassEffect()
	: blur( new BlurEffect ),
	core( new MyRainOnGlassCore )
{
}



bool MyRainOnGlassEffect::set_float( const std::string &key, float value )
{
	if ( key == "radius" )
		return blur->set_float( key, value );
	return core->set_float( key, value );
}



// like the glow of Movit: the picture goes to the shader and, blurred, to it again
void MyRainOnGlassEffect::rewrite_graph( EffectChain *graph, Node *self )
{
	assert( self->incoming_links.size() == 1 );
	Node *input = self->incoming_links[0];
	Node *blur_node = graph->add_node( blur );
	Node *core_node = graph->add_node( core );
	graph->replace_receiver( self, core_node );
	graph->connect_nodes( input, blur_node );
	graph->connect_nodes( blur_node, core_node );
	graph->replace_sender( self, core_node );
	self->disabled = true;
}



GLRainOnGlass::GLRainOnGlass( QString id, QString name ) : GLFilter( id, name )
{
	amount = addParameter( "amount", tr("Rain:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	dropsize = addParameter( "dropsize", tr("Size of the drops:"), Parameter::PDOUBLE, 0.6, 0.5, 2.0, true );
	speed = addParameter( "speed", tr("Speed:"), Parameter::PDOUBLE, 1.0, 0.0, 3.0, true );
	fallspeed = addParameter( "fallspeed", tr("Speed of the falls:"), Parameter::PDOUBLE, 1.0, 0.2, 3.0, true );
	runs = addParameter( "runs", tr("Drops falling without stopping:"), Parameter::PDOUBLE, 0.3, 0.0, 1.0, true );
	fog = addParameter( "fog", tr("Fog:"), Parameter::PDOUBLE, 0.3, 0.0, 2.0, true );
	refraction = addParameter( "refraction", tr("Refraction:"), Parameter::PDOUBLE, 0.6, 0.0, 1.0, true );
	trails = addParameter( "trails", tr("Trails:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	droplets = addParameter( "droplets", tr("Fine droplets:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	tint = addParameter( "tint", tr("Cold tint:"), Parameter::PDOUBLE, 0.15, 0.0, 1.0, true );
}



bool GLRainOnGlass::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( p );
	Effect *e = el.first();
	// the fog is as strong on a large picture as on a small one
	bool ok = e->set_float( "radius", src->glWidth * 0.014 * getParamValue( fog, pts ).toFloat() );
	ok = e->set_float( "time", pts / MICROSECOND ) && ok;
	ok = e->set_float( "amount", getParamValue( amount, pts ).toFloat() ) && ok;
	ok = e->set_float( "dropsize", getParamValue( dropsize, pts ).toFloat() ) && ok;
	ok = e->set_float( "speed", getParamValue( speed, pts ).toFloat() ) && ok;
	ok = e->set_float( "fallspeed", getParamValue( fallspeed, pts ).toFloat() ) && ok;
	ok = e->set_float( "runs", getParamValue( runs, pts ).toFloat() ) && ok;
	ok = e->set_float( "refraction", getParamValue( refraction, pts ).toFloat() ) && ok;
	ok = e->set_float( "trails", getParamValue( trails, pts ).toFloat() ) && ok;
	ok = e->set_float( "droplets", getParamValue( droplets, pts ).toFloat() ) && ok;
	ok = e->set_float( "tint", getParamValue( tint, pts ).toFloat() ) && ok;
	return ok;
}



QList<Effect*> GLRainOnGlass::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new MyRainOnGlassEffect() );
	return list;
}
