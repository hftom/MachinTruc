// Gives back some energy to the highlights, which a video clips, so that a
// small light keeps its color once spread; and the reverse after the blur.
// On the largest channel, so that the hue does not change.
vec4 FUNCNAME(vec2 tc) {
	vec4 x = INPUT(tc);
	float m = max(max(x.r, x.g), x.b);
#if INVERSE
	x.rgb /= 1.0 + PREFIX(amount) * max(m, 0.0);
#else
	x.rgb /= 1.0 - PREFIX(amount) * clamp(m, 0.0, 1.0);
#endif
	return x;
}
#undef INVERSE
