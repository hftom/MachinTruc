// structure tensor of the picture
vec4 FUNCNAME(vec2 tc) {
	vec2 p = PREFIX(step);
	vec3 a = INPUT(tc + p * vec2(-1.0, -1.0)).rgb, b = INPUT(tc + p * vec2(0.0, -1.0)).rgb;
	vec3 c = INPUT(tc + p * vec2(1.0, -1.0)).rgb, d = INPUT(tc + p * vec2(-1.0, 0.0)).rgb;
	vec3 f = INPUT(tc + p * vec2(1.0, 0.0)).rgb, g = INPUT(tc + p * vec2(-1.0, 1.0)).rgb;
	vec3 h = INPUT(tc + p * vec2(0.0, 1.0)).rgb, i = INPUT(tc + p * vec2(1.0, 1.0)).rgb;
	vec3 gx = (c + 2.0 * f + i - a - 2.0 * d - g) / 4.0;
	vec3 gy = (g + 2.0 * h + i - a - 2.0 * b - c) / 4.0;
	return vec4(dot(gx, gx), dot(gy, gy), dot(gx, gy), 1.0);
}
