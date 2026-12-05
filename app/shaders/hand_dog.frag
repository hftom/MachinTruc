// the two gaussians across the edges. INPUT1: picture, INPUT2: tensor
vec4 FUNCNAME(vec2 tc) {
	vec3 m = INPUT2(tc).xyz;
	float phi = 0.5 * atan(2.0 * m.z, m.x - m.y + 1e-9);
	vec2 n = vec2(cos(phi), sin(phi)) * PREFIX(step);
	float s1 = 0.9 * PREFIX(width), s2 = 1.6 * s1;
	float a = 0.0, b = 0.0, wa = 0.0, wb = 0.0;
	for (int i = -6; i <= 6; i++) {
		float x = float(i) * s2 * 2.2 / 6.0;
		float l = dot(INPUT1(tc + n * x).rgb, vec3(0.299, 0.587, 0.114));
		float k1 = exp(-x * x / (2.0 * s1 * s1)), k2 = exp(-x * x / (2.0 * s2 * s2));
		a += k1 * l;
		wa += k1;
		b += k2 * l;
		wb += k2;
	}
	return vec4(a / wa, b / wb, 0.0, 1.0);
}
