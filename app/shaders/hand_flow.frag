// smooth the gaussians along the edges, then keep what is darker than around.
// INPUT1: gaussians, INPUT2: tensor
vec2 PREFIX(normal)(vec2 tc) {
	vec3 m = INPUT2(tc).xyz;
	float phi = 0.5 * atan(2.0 * m.z, m.x - m.y + 1e-9);
	return vec2(cos(phi), sin(phi));
}

vec4 FUNCNAME(vec2 tc) {
	vec2 sum = INPUT1(tc).rg;
	float w = 1.0;
	for (float side = -1.0; side < 2.0; side += 2.0) {
		vec2 p = tc;
		vec2 prev = vec2(0.0);
		for (int i = 1; i <= 6; i++) {
			vec2 n = PREFIX(normal)(p);
			vec2 t = vec2(-n.y, n.x) * side;
			if (i > 1 && dot(t, prev) < 0.0)
				t = -t;
			prev = t;
			p += t * PREFIX(step) * 1.2;
			float x = float(i) * 1.2;
			float k = exp(-x * x / 18.0);
			sum += k * INPUT1(p).rg;
			w += k;
		}
	}
	sum /= w;
	// relative contrast: no outline around the highlights. The more sketching is
	// asked for, the fainter the details which get a line.
	float threshold = 0.018 - 0.016 * PREFIX(detail);
	float gain = 20.0 + 4.0 * PREFIX(detail);
	float line = clamp(((sum.y - sum.x) / (sum.y * sum.y + 0.12) - threshold) * gain, 0.0, 1.0);
	return vec4(line, sum.x, sum.y, 1.0);
}
