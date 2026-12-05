// edge preserving smoothing, run in turn across the edges (along = 0) and
// along them. INPUT1: picture, INPUT2: tensor
vec4 FUNCNAME(vec2 tc) {
	vec3 m = INPUT2(tc).xyz;
	float phi = 0.5 * atan(2.0 * m.z, m.x - m.y + 1e-9);
	vec2 n = vec2(cos(phi), sin(phi));
	vec2 d = PREFIX(along) < 0.5 ? n : vec2(-n.y, n.x);
	float s = PREFIX(along) < 0.5 ? 3.0 : 5.0;
	vec4 c0 = INPUT1(tc);
	vec3 sum = c0.rgb;
	float w = 1.0;
	for (int i = 1; i <= 6; i++) {
		float x = float(i) * s / 3.0;
		for (float side = -1.0; side < 2.0; side += 2.0) {
			vec3 c = INPUT1(tc + side * d * x * PREFIX(step)).rgb;
			vec3 dc = c - c0.rgb;
			float k = exp(-x * x / (2.0 * s * s) - dot(dc, dc) / (2.0 * 0.11 * 0.11));
			sum += k * c;
			w += k;
		}
	}
	return vec4(sum / w, c0.a);
}
