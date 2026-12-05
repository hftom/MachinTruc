// Ink and watercolor. INPUT1: picture, INPUT2: smoothed picture, INPUT3: lines
float PREFIX(hash)(vec2 p) {
	p = fract(p * vec2(0.1031, 0.1030));
	p += dot(p, p.yx + 33.33);
	return fract((p.x + p.y) * p.x);
}

float PREFIX(noise)(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(PREFIX(hash)(i), PREFIX(hash)(i + vec2(1.0, 0.0)), f.x),
		mix(PREFIX(hash)(i + vec2(0.0, 1.0)), PREFIX(hash)(i + vec2(1.0, 1.0)), f.x), f.y);
}

float PREFIX(fbm)(vec2 p) {
	return 0.5 * PREFIX(noise)(p) + 0.3 * PREFIX(noise)(p * 2.03 + 7.1) + 0.2 * PREFIX(noise)(p * 4.01 + 3.3);
}

float PREFIX(lum)(vec3 c) {
	return dot(c, vec3(0.299, 0.587, 0.114));
}

vec3 PREFIX(decode)(vec3 c) {
	c = clamp(c, 0.0, 1.0);
	return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c));
}

vec4 FUNCNAME(vec2 tc) {
	// position in pixels of a 720 lines picture, from the top left corner
	vec2 q = vec2(tc.x, 1.0 - tc.y) / PREFIX(step);
	// the lines are never exactly where the edges are
	vec2 wob = (vec2(PREFIX(noise)(q / 23.0), PREFIX(noise)(q / 23.0 + 51.0)) - 0.5) * 3.0 * PREFIX(step);
	vec4 src = INPUT1(tc);
	float line = clamp(INPUT3(tc + wob).r * PREFIX(lines), 0.0, 1.0);
	float grain = 0.65 * PREFIX(noise)(q / 1.7) + 0.35 * PREFIX(noise)(q / 4.5);
	grain = 0.5 + (grain - 0.5) * PREFIX(paper);

	// the paint does not keep inside the lines
	vec2 warp = (vec2(PREFIX(fbm)(q / 14.0), PREFIX(fbm)(q / 14.0 + 19.0)) - 0.5) * 9.0 * PREFIX(step);
	vec3 sm = INPUT2(tc + warp).rgb;
	float l = PREFIX(lum)(sm);
	vec3 c = clamp(mix(vec3(l), sm, 1.25 * PREFIX(color)), 0.0, 1.0);
	c = pow(c, vec3(0.78));
	// soft washes
	float lv = PREFIX(lum)(c) * 5.0;
	float level = (floor(lv) + smoothstep(0.3, 0.7, fract(lv))) / 5.0;
	c *= mix(1.0, (level + 0.08) / (PREFIX(lum)(c) + 0.08), 0.6);
	// pigment gathering at the borders of the washes
	vec2 px = 3.0 * PREFIX(step);
	vec3 around = (INPUT2(tc + warp + vec2(px.x, 0.0)).rgb + INPUT2(tc + warp - vec2(px.x, 0.0)).rgb
		+ INPUT2(tc + warp + vec2(0.0, px.y)).rgb + INPUT2(tc + warp - vec2(0.0, px.y)).rgb) / 4.0;
	float rim = clamp(length(around - sm) * 3.5, 0.0, 1.0);
	float density = 0.82 + 0.36 * PREFIX(fbm)(q / 90.0) + 0.14 * (grain - 0.5) + 0.4 * rim;
	// thinner or thicker paint: density acts on what the pigment absorbs
	c = clamp(1.0 - (1.0 - c) * density, 0.0, 1.0);
	float white = smoothstep(0.78, 0.98, PREFIX(lum)(c));
	c = mix(c, vec3(1.0), white * 0.45);

	vec3 col = c * mix(vec3(1.0), vec3(0.975, 0.962, 0.935), PREFIX(paper));
	col = mix(col, col * vec3(0.16, 0.13, 0.14), line * 0.85);
	col -= (0.5 - grain) * 0.07;

	// back to premultiplied linear light, the transparency of the picture kept
	return vec4(PREFIX(decode)(col) * src.a, src.a);
}
