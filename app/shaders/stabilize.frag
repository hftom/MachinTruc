uniform vec2 PREFIX(factor);
uniform vec2 PREFIX(cosSin);
uniform vec2 PREFIX(offset);
// size of the input in pixels
uniform vec2 PREFIX(size);

// Catmull-Rom weights of the four texels around a position, from the fraction f
void PREFIX(weights)(float f, out vec4 w) {
	float f2 = f * f, f3 = f2 * f;
	w = vec4(-0.5 * f3 + f2 - 0.5 * f,
		1.5 * f3 - 2.5 * f2 + 1.0,
		-1.5 * f3 + 2.0 * f2 + 0.5 * f,
		0.5 * f3 - 0.5 * f2);
}

vec4 FUNCNAME( vec2 tc ) {
	tc -= 0.5;
	tc *= PREFIX(factor);
	tc *= mat2( PREFIX(cosSin).x, PREFIX(cosSin).y, -PREFIX(cosSin).y, PREFIX(cosSin).x );
	tc /= PREFIX(factor);
	tc -= PREFIX(offset);
	tc += 0.5;

	// Bicubic, not the bilinear of the texture: a picture moved by a fraction of a
	// pixel and zoomed would lose half of its fine detail.
	vec2 p = tc * PREFIX(size) - 0.5;
	vec2 base = floor(p);
	vec4 wx, wy;
	PREFIX(weights)(p.x - base.x, wx);
	PREFIX(weights)(p.y - base.y, wy);
	vec4 sum = vec4(0.0);
	for (int j = 0; j < 4; ++j) {
		vec4 row = vec4(0.0);
		for (int i = 0; i < 4; ++i)
			row += wx[i] * INPUT( (base + vec2(float(i) - 0.5, float(j) - 0.5)) / PREFIX(size) );
		sum += wy[j] * row;
	}
	return clamp( sum, vec4(0.0), vec4(1.0) );
}
