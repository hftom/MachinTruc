// What is probably subject. Once blurred, values close to 1 are only found far
// from any screen: this is the core of the subject.

vec4 FUNCNAME( vec2 tc ) {
	return vec4( step( 0.4, INPUT( tc ).a ) );
}
