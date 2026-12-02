#include "engine/util.h"

#include "vfx/glchromakey.h"



GLChromaKey::GLChromaKey( QString id, QString name ) : GLFilter( id, name )
{
	color = addParameter( "color", tr("Screen color:"), Parameter::PRGBCOLOR, QColor( 0, 177, 64 ), QColor( 0, 0, 0 ), QColor( 255, 255, 255 ), false );
	showMatte = addBooleanParameter( "showMatte", tr("Show matte"), 0 );
	gain = addParameter( "gain", tr("Strength:"), Parameter::PDOUBLE, 1.0, 0.5, 2.0, true );
	balance = addParameter( "balance", tr("Color protection:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	clipBlack = addParameter( "clipBlack", tr("Clean background:"), Parameter::PDOUBLE, 0.05, 0.0, 0.5, true );
	clipWhite = addParameter( "clipWhite", tr("Solid foreground:"), Parameter::PDOUBLE, 0.95, 0.5, 1.0, true );
	smoothing = addParameter( "smoothing", tr("Noise smoothing:"), Parameter::PDOUBLE, 0.5, 0.0, 1.0, false );
	fill = addParameter( "fill", tr("Fill interior:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
	shrink = addParameter( "shrink", tr("Shrink edge:"), Parameter::PDOUBLE, 0.0, 0.0, 8.0, true );
	soften = addParameter( "soften", tr("Soften edge:"), Parameter::PDOUBLE, 0.0, 0.0, 4.0, true );
	spill = addParameter( "spill", tr("Spill removal:"), Parameter::PDOUBLE, 1.0, 0.0, 2.0, true );
	edgeColor = addParameter( "edgeColor", tr("Repaint edges:"), Parameter::PDOUBLE, 1.0, 0.0, 1.0, true );
}



bool GLChromaKey::process( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED( p );
	QColor c = getParamValue( color ).value<QColor>();
	bool isBlue = c.blue() > c.green();
	sRgbColorToLinear( c );
	RGBTriplet col = RGBTriplet( c.redF(), c.greenF(), c.blueF() );
	// distances are given for a 1080 lines image
	double scale = src->glHeight / 1080.0;
	double sh = getParamValue( shrink, pts ).toDouble() * scale;

	Effect *e = el[0];
	return e->set_vec3( "key_color", (float*)&col )
		&& e->set_float( "blue", isBlue ? 1.0f : 0.0f )
		&& e->set_float( "balance", getParamValue( balance, pts ).toFloat() )
		&& e->set_float( "gain", getParamValue( gain, pts ).toFloat() )
		&& e->set_float( "clip_black", getParamValue( clipBlack, pts ).toFloat() )
		&& e->set_float( "clip_white", getParamValue( clipWhite, pts ).toFloat() )
		&& e->set_float( "smoothing", getParamValue( smoothing ).toFloat() )
		&& e->set_float( "edge_color", getParamValue( edgeColor, pts ).toFloat() )
		&& e->set_float( "fill", getParamValue( fill, pts ).toFloat() )
		&& e->set_float( "shrink", sh )
		&& e->set_float( "soften", getParamValue( soften, pts ).toDouble() * scale )
		&& e->set_float( "spill", getParamValue( spill, pts ).toFloat() )
		&& e->set_float( "show_matte", getParamValue( showMatte ).toInt() ? 1.0f : 0.0f )
		&& e->set_float( "screen_radius", qMax( 1.0, src->glWidth * 0.03 ) )
		&& e->set_float( "solid_radius", qMax( 1.0, src->glWidth * 0.019 ) )
		&& e->set_float( "core_radius", qMax( 1.0, src->glWidth * 0.006 ) )
		&& e->set_float( "shrink_radius", qMax( 0.1, sh ) );
}



QList<Effect*> GLChromaKey::getMovitEffects()
{
	QList<Effect*> list;
	list.append( new ChromaKeyEffect() );
	return list;
}



KeyShaderEffect::KeyShaderEffect() : keyColor( 0.0f, 0.44f, 0.05f ),
	blue( 0 ), balance( 1 ), width( 1920 ), height( 1080 )
{
	register_vec3( "key_color", (float*)&keyColor );
	register_float( "blue", &blue );
	register_float( "balance", &balance );
}



void KeyShaderEffect::inform_input_size( unsigned input_num, unsigned w, unsigned h )
{
	if ( input_num == 0 ) {
		width = w;
		height = h;
	}
}



void KeyShaderEffect::set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num )
{
	Effect::set_gl_state( glsl_program_num, prefix, sampler_num );
	float texel[2] = { 1.0f / width, 1.0f / height };
	set_uniform_vec2( glsl_program_num, prefix, "texel", texel );
}



KeyMatteEffect::KeyMatteEffect() : gain( 1 ), clipBlack( 0.05f ), clipWhite( 0.95f ), smoothing( 0.5f )
{
	register_float( "gain", &gain );
	register_float( "clip_black", &clipBlack );
	register_float( "clip_white", &clipWhite );
	register_float( "smoothing", &smoothing );
}



KeyFinalEffect::KeyFinalEffect() : shrink( 0 ), soften( 0 ), spill( 1 ), showMatte( 0 ), fill( 1 ), edgeColor( 1 )
{
	register_float( "shrink", &shrink );
	register_float( "soften", &soften );
	register_float( "spill", &spill );
	register_float( "show_matte", &showMatte );
	register_float( "fill", &fill );
	register_float( "edge_color", &edgeColor );
}



KeyRefineEffect::KeyRefineEffect() : clipBlack( 0.05f ), clipWhite( 0.95f )
{
	register_float( "clip_black", &clipBlack );
	register_float( "clip_white", &clipWhite );
}



ChromaKeyEffect::ChromaKeyEffect()
	: screenBlur( new movit::BlurEffect ),
	  erodeBlur( new movit::BlurEffect ),
	  solidBlur( new movit::BlurEffect ),
	  coreBlur( new movit::BlurEffect ),
	  shrinkBlur( new movit::BlurEffect ),
	  screen( new KeyScreenEffect ),
	  matte( new KeyMatteEffect ),
	  solid( new KeySolidEffect ),
	  refine( new KeyRefineEffect ),
	  detail( new KeyDetailEffect ),
	  core( new KeyCoreEffect ),
	  finalPass( new KeyFinalEffect )
{
	bool ok = erodeBlur->set_float( "radius", 1.5f );
	assert( ok );
	(void)ok;
}



void ChromaKeyEffect::rewrite_graph( EffectChain *graph, Node *self )
{
	assert( self->incoming_links.size() == 1 );
	Node *input = self->incoming_links[0];

	Node *screen_node = graph->add_node( screen );
	Node *screen_blur_node = graph->add_node( screenBlur );
	Node *matte_node = graph->add_node( matte );
	Node *erode_node = graph->add_node( erodeBlur );
	Node *solid_node = graph->add_node( solid );
	Node *solid_blur_node = graph->add_node( solidBlur );
	Node *refine_node = graph->add_node( refine );
	Node *detail_node = graph->add_node( detail );
	Node *core_node = graph->add_node( core );
	Node *core_blur_node = graph->add_node( coreBlur );
	Node *shrink_node = graph->add_node( shrinkBlur );
	Node *final_node = graph->add_node( finalPass );

	graph->replace_receiver( self, screen_node );
	graph->connect_nodes( screen_node, screen_blur_node );

	graph->connect_nodes( input, matte_node );
	graph->connect_nodes( screen_blur_node, matte_node );
	graph->connect_nodes( matte_node, erode_node );

	graph->connect_nodes( input, solid_node );
	graph->connect_nodes( erode_node, solid_node );
	graph->connect_nodes( solid_node, solid_blur_node );

	graph->connect_nodes( input, refine_node );
	graph->connect_nodes( matte_node, refine_node );
	graph->connect_nodes( solid_blur_node, refine_node );
	graph->connect_nodes( screen_blur_node, refine_node );

	graph->connect_nodes( input, detail_node );
	graph->connect_nodes( refine_node, detail_node );
	graph->connect_nodes( detail_node, shrink_node );
	graph->connect_nodes( detail_node, core_node );
	graph->connect_nodes( core_node, core_blur_node );

	graph->connect_nodes( input, final_node );
	graph->connect_nodes( detail_node, final_node );
	graph->connect_nodes( shrink_node, final_node );
	graph->connect_nodes( screen_blur_node, final_node );
	graph->connect_nodes( core_blur_node, final_node );
	graph->connect_nodes( solid_blur_node, final_node );

	graph->replace_sender( self, final_node );
	self->disabled = true;
}



bool ChromaKeyEffect::set_float( const std::string &key, float value )
{
	if ( key == "screen_radius" )
		return screenBlur->set_float( "radius", value );
	if ( key == "solid_radius" )
		return solidBlur->set_float( "radius", value );
	if ( key == "core_radius" )
		return coreBlur->set_float( "radius", value );
	if ( key == "shrink_radius" )
		return shrinkBlur->set_float( "radius", value );
	if ( key == "blue" || key == "balance" )
		return screen->set_float( key, value )
			&& matte->set_float( key, value )
			&& solid->set_float( key, value )
			&& refine->set_float( key, value )
			&& detail->set_float( key, value )
			&& core->set_float( key, value )
			&& finalPass->set_float( key, value );
	if ( key == "clip_black" || key == "clip_white" )
		return matte->set_float( key, value )
			&& refine->set_float( key, value );
	if ( key == "gain" || key == "smoothing" )
		return matte->set_float( key, value );
	return finalPass->set_float( key, value );
}



bool ChromaKeyEffect::set_vec3( const std::string &key, const float *values )
{
	return screen->set_vec3( key, values )
		&& matte->set_vec3( key, values )
		&& solid->set_vec3( key, values )
		&& refine->set_vec3( key, values )
		&& detail->set_vec3( key, values )
		&& core->set_vec3( key, values )
		&& finalPass->set_vec3( key, values );
}
