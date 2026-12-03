#include <math.h>

#include <movit/blur_effect.h>

#include "glmask.h"



GLMask::GLMask(QString id, QString name ) : GLFilter( id, name ), picking( false )
{
}



void GLMask::setParameters()
{
	selectionMode = addParameter( "selectionMode", tr("Selection:"), Parameter::PGROUPCOMBO, 0, 0, 0, false );
	// common to all modes, so placed before the groups
	invertColor = addBooleanParameter( "invert", tr("Invert selection"), 0 );
	showColor = addBooleanParameter( "showColor", tr("Show selection"), 0 );

	// the order of the groups gives the values of selectionMode
	addParameter( "colorGroup", tr("Color"), Parameter::PGROUPITEM, 0, 0, 0, false );
	color = addParameter( "color", tr("Color:"), Parameter::PPICKCOLOR, QColor( 200, 150, 120 ), "", "", false );
	tolerance = addParameter( "tolerance", tr("Tolerance:"), Parameter::PDOUBLE, 0.12, 0.0, 1.0, false );
	softness = addParameter( "softness", tr("Softness:"), Parameter::PDOUBLE, 0.1, 0.0, 1.0, false );
	lumaWeight = addParameter( "lumaWeight", tr("Brightness matters:"), Parameter::PDOUBLE, 0.2, 0.0, 1.0, false );
	smoothColor = addParameter( "smoothColor", tr("Smooth selection"), Parameter::PDOUBLE, 0.0, 0.0, 1.0, false );

	addParameter( "shapeGroup", tr("Shape"), Parameter::PGROUPITEM, 0, 0, 0, false );
	rectangle = addBooleanParameter( "shapeRectangle", tr("Rectangle"), 0 );
	// these ids are known by the on video display and the animation editor
	xOffset = addParameter( "xOffset", tr("X offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	yOffset = addParameter( "yOffset", tr("Y offset:"), Parameter::PINPUTDOUBLE, 0.0, -110.0, 110.0, true, "%" );
	sizePercent = addParameter( "sizePercent", tr("Size:"), Parameter::PINPUTDOUBLE, 100.0, 0.0, 1000.0, true, "%" );
	shapeWidth = addParameter( "shapeWidth", tr("Width:"), Parameter::PDOUBLE, 25.0, 1.0, 200.0, true, "%" );
	shapeHeight = addParameter( "shapeHeight", tr("Height:"), Parameter::PDOUBLE, 40.0, 1.0, 200.0, true, "%" );
	shapeAngle = addParameter( "shapeAngle", tr("Rotation angle:"), Parameter::PDOUBLE, 0.0, -180.0, 180.0, true );
	shapeRound = addParameter( "shapeRound", tr("Round corners:"), Parameter::PDOUBLE, 0.0, 0.0, 1.0, false );
	shapeSoft = addParameter( "shapeSoft", tr("Soft edge:"), Parameter::PDOUBLE, 2.0, 0.0, 30.0, true, "%" );
}



void GLMask::ovdUpdate( QString type, QVariant val )
{
	if ( type == "translate" )
		ovdOffset = val;
	else if ( type == "scale" )
		ovdScale = val;
	else if ( type == "stretch" )
		ovdStretch = val;
}



QString GLMask::getMaskDescriptor( double pts, Frame *src, Profile *p  )
{
	Q_UNUSED(pts);
	Q_UNUSED(src);
	Q_UNUSED(p);
	// The movit effects of the selection are created at chain finalize, and are
	// accessed in processMask: print our pointer to make sure the chain is rebuilt.
	QString ptr = QString::asprintf("%p", this);
	switch (getParamValue(selectionMode).toInt()) {
		case COLORSELECTION: return QString("color %1 %2 %3 %4").arg(getParamValue(invertColor).toInt())
					.arg(getParamValue(showColor).toInt())
					.arg(getParamValue(smoothColor).toDouble() > 0 ? 1 : 0)
					.arg(ptr);
		case SHAPESELECTION: return QString("shape %1 %2 %3").arg(getParamValue(invertColor).toInt())
					.arg(getParamValue(showColor).toInt())
					.arg(ptr);
		default: return "";
	}
}



bool GLMask::processMask( const QList<Effect*> &el, double pts, Frame *src, Profile *p )
{
	Q_UNUSED(p);
	int mode = getParamValue(selectionMode).toInt();

	// mouse changes, animated parameters are left to the animation editor
	if ( !ovdStretch.isNull() ) {
		// width and height of the shape before its size factor, in pixels
		QPointF size = ovdStretch.toPointF();
		double nw = qBound( 1.0, size.x() * 100.0 / src->glWidth, shapeWidth->max.toDouble() );
		double nh = qBound( 1.0, size.y() * 100.0 / src->glHeight, shapeHeight->max.toDouble() );
		// an animated dimension can't be stretched, so don't move the shape either
		if ( (shapeWidth->graph.keys.count() && qAbs( nw - getParamValue( shapeWidth, pts ).toDouble() ) > 0.5)
			|| (shapeHeight->graph.keys.count() && qAbs( nh - getParamValue( shapeHeight, pts ).toDouble() ) > 0.5) )
			ovdOffset = QVariant();
		if ( !shapeWidth->graph.keys.count() )
			shapeWidth->value = nw;
		if ( !shapeHeight->graph.keys.count() )
			shapeHeight->value = nh;
		ovdStretch = QVariant();
	}
	if ( !ovdOffset.isNull() ) {
		QPointF pos = ovdOffset.toPointF();
		if ( !xOffset->graph.keys.count() )
			xOffset->value = pos.x() * 100.0 / src->glWidth;
		if ( !yOffset->graph.keys.count() )
			yOffset->value = pos.y() * 100.0 / src->glHeight;
		ovdOffset = QVariant();
	}
	if ( !ovdScale.isNull() ) {
		if ( !sizePercent->graph.keys.count() )
			sizePercent->value = ovdScale.toPointF().x();
		ovdScale = QVariant();
	}

	double zoom = getParamValue( sizePercent, pts ).toDouble() / 100.0;
	double cx = getParamValue( xOffset, pts ).toDouble() / 100.0;
	double cy = getParamValue( yOffset, pts ).toDouble() / 100.0;
	double w = getParamValue( shapeWidth, pts ).toDouble() / 100.0;
	double h = getParamValue( shapeHeight, pts ).toDouble() / 100.0;
	double angle = getParamValue( shapeAngle, pts ).toDouble() * M_PI / 180.0;

	if ( mode == SHAPESELECTION && ovdEnabled() ) {
		double bw = w * src->glWidth, bh = h * src->glHeight;
		src->glOVD = FilterTransform::SCALE | FilterTransform::TRANSLATE | FilterTransform::STRETCH;
		src->glOVDRect = QRectF( -bw / 2.0, -bh / 2.0, bw, bh );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::SCALE, qMax( 1e-6, zoom ), qMax( 1e-6, zoom ) ) );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::ROTATE, angle ) );
		src->glOVDTransformList.append( FilterTransform( FilterTransform::TRANSLATE, cx * src->glWidth, cy * src->glHeight ) );
	}

	PseudoEffect *e = (PseudoEffect*)el[0];
	// the chain may have been built for another mode
	if ( e->mode != mode || !e->mask || !e->mix )
		return true;

	bool ok = e->mix->set_float( "bypass", picking ? 1.0f : 0.0f );

	if ( mode == COLORSELECTION ) {
		QColor c = getParamValue( color ).value<QColor>();
		RGBTriplet col = RGBTriplet( c.redF(), c.greenF(), c.blueF() );
		if ( e->blur )
			ok &= e->blur->set_float( "radius", qMax( 0.01, getParamValue( smoothColor ).toDouble() * 4.0 ) );
		return ok && e->mask->set_vec3( "key_color", (float*)&col )
			&& e->mask->set_float( "tolerance", getParamValue( tolerance ).toFloat() )
			&& e->mask->set_float( "softness", getParamValue( softness ).toFloat() )
			&& e->mask->set_float( "luma_weight", getParamValue( lumaWeight ).toFloat() );
	}

	return ok && e->mask->set_float( "center_x", cx )
		&& e->mask->set_float( "center_y", cy )
		&& e->mask->set_float( "shape_width", w * zoom )
		&& e->mask->set_float( "shape_height", h * zoom )
		&& e->mask->set_float( "angle", angle )
		&& e->mask->set_float( "rounding", getParamValue( shapeRound ).toFloat() )
		&& e->mask->set_float( "feather", getParamValue( shapeSoft, pts ).toDouble() / 100.0 )
		&& e->mask->set_float( "sar", src->glSAR )
		&& e->mask->set_float( "rectangle", getParamValue( rectangle ).toInt() ? 1.0f : 0.0f );
}



void GLMask::setGraph( EffectChain *graph, Node *input, Node *receiverSender, Node *effect, PseudoEffect *owner )
{
	int mode = getParamValue(selectionMode).toInt();
	owner->mode = mode;
	owner->mask = owner->mix = owner->blur = NULL;

	if ( mode != COLORSELECTION && mode != SHAPESELECTION ) {
		graph->replace_receiver(receiverSender, effect);
		graph->replace_sender(receiverSender, effect);
		return;
	}

	if ( mode == COLORSELECTION )
		owner->mask = new MaskEffect();
	else
		owner->mask = new ShapeMaskEffect();
	owner->mix = new MixMaskEffect();
	owner->mix->set_int("invert", getParamValue(invertColor).toInt())
	&& owner->mix->set_int("show", getParamValue(showColor).toInt());

	Node *mask_node = graph->add_node(owner->mask);
	Node *mix_node = graph->add_node(owner->mix);
	graph->replace_receiver(receiverSender, mask_node);
	graph->connect_nodes(input, effect);

	graph->connect_nodes(input, mix_node);
	graph->connect_nodes(effect, mix_node);

	if ( mode == COLORSELECTION && getParamValue(smoothColor).toDouble() > 0 ) {
		owner->blur = new BlurEffect;
		owner->blur->set_int( "num_taps", 6 ) && true;
		Node *blur_node = graph->add_node(owner->blur);
		graph->connect_nodes(mask_node, blur_node);
		graph->connect_nodes(blur_node, mix_node);
	}
	else
		graph->connect_nodes(mask_node, mix_node);

	graph->replace_sender(receiverSender, mix_node);
}



MaskEffect::MaskEffect() : keyColor(0.5f, 0.5f, 0.5f),
	tolerance(0),
	softness(0),
	lumaWeight(0),
	width(1),
	height(1)
{
	register_vec3("key_color", (float*)&keyColor);
	register_float("tolerance", &tolerance);
	register_float("softness", &softness);
	register_float("luma_weight", &lumaWeight);
}



std::string MaskEffect::effect_type_id() const
{
	return "MaskEffect";
}



std::string MaskEffect::output_fragment_shader()
{
	return GLFilter::getShader("mask.frag");
}



void MaskEffect::inform_input_size( unsigned, unsigned w, unsigned h )
{
	width = w;
	height = h;
}



void MaskEffect::set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num )
{
	Effect::set_gl_state( glsl_program_num, prefix, sampler_num );
	float texel[2] = { 1.0f / width, 1.0f / height };
	set_uniform_vec2( glsl_program_num, prefix, "texel", texel );
}



ShapeMaskEffect::ShapeMaskEffect() : centerX(0), centerY(0), shapeWidth(0.25f), shapeHeight(0.4f),
	angle(0), rounding(0), feather(0.02f), sar(1), rectangle(0), width(1), height(1)
{
	register_float("center_x", &centerX);
	register_float("center_y", &centerY);
	register_float("shape_width", &shapeWidth);
	register_float("shape_height", &shapeHeight);
	register_float("angle", &angle);
	register_float("rounding", &rounding);
	register_float("feather", &feather);
	register_float("sar", &sar);
	register_float("rectangle", &rectangle);
}



std::string ShapeMaskEffect::effect_type_id() const
{
	return "ShapeMaskEffect";
}



std::string ShapeMaskEffect::output_fragment_shader()
{
	return GLFilter::getShader("mask_shape.frag");
}



void ShapeMaskEffect::inform_input_size( unsigned, unsigned w, unsigned h )
{
	width = w;
	height = h;
}



void ShapeMaskEffect::set_gl_state( GLuint glsl_program_num, const std::string &prefix, unsigned *sampler_num )
{
	Effect::set_gl_state( glsl_program_num, prefix, sampler_num );
	float size[2] = { width, height };
	set_uniform_vec2( glsl_program_num, prefix, "size", size );
}



MixMaskEffect::MixMaskEffect() : invert(0), show(0), bypass(0)
{
	register_int("invert", &invert);
	register_int("show", &show);
	register_float("bypass", &bypass);
}



std::string MixMaskEffect::effect_type_id() const
{
	return "MixMaskEffect";
}



std::string MixMaskEffect::output_fragment_shader()
{
	QString s = GLFilter::getQStringShader("mix_mask.frag");
	if ( invert )
		s.prepend( "#define INVERT 1\n" );
	else
		s.prepend( "#define INVERT 0\n" );
	if ( show )
		s.prepend( "#define SHOW 1\n" );
	else
		s.prepend( "#define SHOW 0\n" );

	return s.toLatin1().data();
}
