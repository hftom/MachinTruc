// the drawing works on gamma encoded, unassociated colors
vec3 PREFIX(encode)(vec3 c) {
	c = clamp(c, 0.0, 1.0);
	return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
}

vec4 FUNCNAME(vec2 tc) {
	vec4 c = INPUT(tc);
	return vec4(PREFIX(encode)(c.rgb / max(c.a, 0.0001)), c.a);
}
