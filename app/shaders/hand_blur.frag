// gaussian blur of the tensor, one direction
uniform vec2 PREFIX(direction);

vec4 FUNCNAME(vec2 tc) {
	vec4 sum = vec4(0.0);
	float w = 0.0;
	for (int i = -6; i <= 6; i++) {
		float k = exp(-float(i * i) / 18.0);
		sum += k * INPUT(tc + PREFIX(direction) * float(i));
		w += k;
	}
	return sum / w;
}
