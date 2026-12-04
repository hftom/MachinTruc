// Takes a part of the input of another size, repeating its edges: adds the
// margin the convolution needs, or removes it.
vec4 FUNCNAME(vec2 tc) {
	vec2 pos = tc * PREFIX(scale) + PREFIX(offset);
	return INPUT(clamp(pos, PREFIX(first), PREFIX(last)));
}
