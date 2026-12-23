// Prototype: slow motion by optical flow, on the GPU.
//
// Reads raw RGB24 pictures on the standard input, writes raw RGB24 pictures on the standard output: N pictures
// for each one read (the first of them is the picture itself, the others lie between it and the next one).
//
//   ffmpeg -i clip -vf bwdif=mode=send_field,format=rgb24 -f rawvideo - |
//     flowslowmo 1920 1080 5 | ffmpeg -f rawvideo -pix_fmt rgb24 -s 1920x1080 -r 250 -i - ...
//
// The flow between two pictures (both ways) comes from a Horn-Schunck scheme on a pyramid, a few warped
// iterations by level and a median filter of the flow between levels. The pictures between them are made
// by warping both with the flow brought to the instant t, and mixed where their flows agree (see interpolate).
//
// Options: --iters N (of the finest level, twice as many at each coarser one, 24; --flatiters: the same at all)  --alpha2 X (smoothness, 0.01)  --flowlevel L (the flow is computed down to
//          the level L of the pyramid, 0 = full size, 1 = half...)  --sigma X (the flows disagree by more than
//          that, in pixels, the picture is left out of the mix, 1.0)  --viz (writes the flow, in colors, not the pictures)
//          --vizmax X (length of the flow which is the brightest, 20 pixels)

#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOffscreenSurface>
#include <QOpenGLFunctions_3_3_Core>
#include <QElapsedTimer>
#include <vector>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <clocale>
#include <string>

static const char *VS = R"(#version 330 core
void main() {
	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
	gl_Position = vec4( p * 2.0 - 1.0, 0.0, 1.0 );
})";

static const char *FS_LUMA = R"(#version 330 core
uniform sampler2D rgb;
out float o;
void main() {
	vec3 c = texelFetch( rgb, ivec2( gl_FragCoord.xy ), 0 ).rgb;
	o = dot( c, vec3( 0.299, 0.587, 0.114 ) );
})";

// half size, from a smoothed picture: the point is between four of the source, and the 3x3 of linear reads around it make the
// weights 1 3 3 1 along each axis. Without that the coarse levels are aliased: what is thinner than two points is a
// different picture at each level, and the scheme, which follows what the pictures have in common, loses the big motions.
static const char *FS_DOWN2 = R"(#version 330 core
uniform sampler2D src;
uniform vec2 dstSize;
out float o;
void main() {
	vec2 c = gl_FragCoord.xy / dstSize;
	vec2 px = 1.0 / vec2( textureSize( src, 0 ) );
	float a = 0.0;
	for ( int j = -1; j <= 1; ++j )
		for ( int i = -1; i <= 1; ++i )
			a += texture( src, c + vec2( i, j ) * px ).r * float( ( 2 - abs( i ) ) * ( 2 - abs( j ) ) );
	o = a * ( 1.0 / 16.0 );
})";

// the flow of a coarser level, brought to this one: the same flow, in pixels of the finer level
static const char *FS_UP = R"(#version 330 core
uniform sampler2D src;
uniform vec2 dstSize;
out vec2 o;
void main() {
	vec2 s = vec2( textureSize( src, 0 ) );
	o = texture( src, gl_FragCoord.xy / dstSize ).xy * ( dstSize / s );
})";

static const char *FS_ITER = R"(#version 330 core
// the difference of flow, in points of the level, under which two neighbours are taken for the same motion
#define EDGE 1.0
uniform sampler2D flow, A, B;
uniform float alpha2, off;
out vec2 o;
void main() {
	vec2 sz = vec2( textureSize( A, 0 ) );
	vec2 px = 1.0 / sz;
	vec2 uv = gl_FragCoord.xy * px;
	vec2 dx = vec2( px.x, 0.0 ), dy = vec2( 0.0, px.y );
	// The average of the flow around the point, where a neighbour counts the less the more its flow differs from the flow of the point
	// (by about 1/the difference): the flow of a moving thing does not run onto the still background around it, nor the other way,
	// and the big motions which are found on the coarse levels are not pulled back by what is around them.
	vec2 fc = texture( flow, uv ).xy;
	vec2 acc = vec2( 0.0 );
	float wsum = 0.0;
	for ( int j = -1; j <= 1; ++j )
		for ( int i = -1; i <= 1; ++i ) {
			if ( i == 0 && j == 0 )
				continue;
			vec2 fn = texture( flow, uv + vec2( i, j ) * px ).xy;
			vec2 dd = fn - fc;
			float w = ( ( i == 0 || j == 0 ) ? 2.0 : 1.0 ) / sqrt( EDGE * EDGE + dot( dd, dd ) );
			acc += w * fn;
			wsum += w;
		}
	vec2 ub = acc / wsum;
	vec2 q = uv + ub * px;
	float r = texture( B, q ).r + off - texture( A, uv ).r;
	float gx = ( ( texture( A, uv + dx ).r - texture( A, uv - dx ).r ) + ( texture( B, q + dx ).r - texture( B, q - dx ).r ) ) * 0.25;
	float gy = ( ( texture( A, uv + dy ).r - texture( A, uv - dy ).r ) + ( texture( B, q + dy ).r - texture( B, q - dy ).r ) ) * 0.25;
	vec2 g = vec2( gx, gy );
	o = ub - g * r / ( alpha2 + dot( g, g ) );
})";

static const char *FS_MEDIAN = R"(#version 330 core
uniform sampler2D flow;
out vec2 o;
#define s2(a,b) { float t = min( a, b ); b = max( a, b ); a = t; }
#define mn3(a,b,c) s2(a,b); s2(a,c)
#define mx3(a,b,c) s2(b,c); s2(a,c)
#define mnmx3(a,b,c) mx3(a,b,c); s2(a,b)
#define mnmx4(a,b,c,d) s2(a,b); s2(c,d); s2(a,c); s2(b,d)
#define mnmx5(a,b,c,d,e) s2(a,b); s2(c,d); mn3(a,c,e); mx3(b,d,e)
#define mnmx6(a,b,c,d,e,f) s2(a,d); s2(b,e); s2(c,f); mn3(a,b,c); mx3(d,e,f)
float median9( float v0, float v1, float v2, float v3, float v4, float v5, float v6, float v7, float v8 ) {
	mnmx6( v0, v1, v2, v3, v4, v5 );
	mnmx5( v1, v2, v3, v4, v6 );
	mnmx4( v2, v3, v4, v7 );
	mnmx3( v3, v4, v8 );
	return v4;
}
void main() {
	ivec2 p = ivec2( gl_FragCoord.xy );
	ivec2 m = textureSize( flow, 0 ) - 1;
	vec2 v[9];
	int k = 0;
	for ( int j = -1; j <= 1; ++j )
		for ( int i = -1; i <= 1; ++i )
			v[k++] = texelFetch( flow, clamp( p + ivec2( i, j ), ivec2( 0 ), m ), 0 ).xy;
	o = vec2( median9( v[0].x, v[1].x, v[2].x, v[3].x, v[4].x, v[5].x, v[6].x, v[7].x, v[8].x ),
		median9( v[0].y, v[1].y, v[2].y, v[3].y, v[4].y, v[5].y, v[6].y, v[7].y, v[8].y ) );
})";

static const char *FS_INTERP = R"(#version 330 core
uniform sampler2D A, B, fAB, fBA;
uniform float t, k;
out vec4 o;
void main() {
	vec2 px = 1.0 / vec2( textureSize( A, 0 ) );
	vec2 uv = gl_FragCoord.xy * px;
	if ( t <= 0.0 ) { o = vec4( texture( A, uv ).rgb, 1.0 ); return; }
	vec2 f01 = texture( fAB, uv ).xy, f10 = texture( fBA, uv ).xy;
	// the flows from the instant t to both pictures, from the two flows between them (Jiang et al.)
	vec2 ft0 = -( 1.0 - t ) * t * f01 + t * t * f10;
	vec2 ft1 = ( 1.0 - t ) * ( 1.0 - t ) * f01 - t * ( 1.0 - t ) * f10;
	vec2 y0 = uv + ft0 * px, y1 = uv + ft1 * px;
	vec3 c0 = texture( A, y0 ).rgb, c1 = texture( B, y1 ).rgb;
	// a point of A which goes to B and comes back where it was: its flow can be trusted
	vec2 g01 = texture( fAB, y0 ).xy;
	vec2 g10 = texture( fBA, y0 + g01 * px ).xy;
	float e0 = length( g01 + g10 );
	vec2 h10 = texture( fBA, y1 ).xy;
	vec2 h01 = texture( fAB, y1 + h10 * px ).xy;
	float e1 = length( h10 + h01 );
	float w0 = ( 1.0 - t ) * exp( -e0 * e0 * k ), w1 = t * exp( -e1 * e1 * k );
	float w = w0 + w1;
	vec3 c = w > 1e-4 ? ( c0 * w0 + c1 * w1 ) / w : mix( c0, c1, t );
	o = vec4( c, 1.0 );
})";

static const char *FS_VIZ = R"(#version 330 core
uniform sampler2D fAB;
uniform float vizmax;
out vec4 o;
void main() {
	vec2 f = texelFetch( fAB, ivec2( gl_FragCoord.xy ), 0 ).xy;
	float a = atan( f.y, f.x ) / 6.2831853 + 0.5;
	float m = min( length( f ) / vizmax, 1.0 );
	vec3 rgb = clamp( abs( mod( a * 6.0 + vec3( 0.0, 4.0, 2.0 ), 6.0 ) - 3.0 ) - 1.0, 0.0, 1.0 );
	o = vec4( mix( vec3( 0.0 ), rgb, 0.25 + 0.75 * m ) * ( m > 0.0 ? 1.0 : 0.0 ), 1.0 );
})";

struct Tex { GLuint id = 0; int w = 0, h = 0; };

class Flow : public QOpenGLFunctions_3_3_Core
{
public:
	int W = 0, H = 0, iters = 24, flowLevel = 0;
	// the coarser the level, the more iterations: they cost almost nothing there, and the big motions are found there
	bool scaleIters = true;
	bool meanComp = true;
	float mean[2] = { 0, 0 };
	float alpha2 = 0.01f, sigma = 1.0f, vizmax = 20.0f;
	bool viz = false;

	GLuint pLuma, pDown, pUp, pIter, pMedian, pInterp, pViz, vao, fbo;
	struct Pyr { std::vector<Tex> luma; };
	struct FlowSet { std::vector<std::array<Tex, 2>> lv; int fin0 = 0; Tex& result() { return lv[0][fin0]; } };
	Pyr pyr[2];			// the pictures A and B (swapped from a pair to the next)
	FlowSet flowAB, flowBA;
	Tex rgb[2], out;
	int levels = 0;

	GLuint compile( const char *fs ) {
		GLuint p = glCreateProgram();
		for ( int i = 0; i < 2; ++i ) {
			GLuint s = glCreateShader( i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER );
			const char *src = i ? fs : VS;
			glShaderSource( s, 1, &src, NULL );
			glCompileShader( s );
			GLint ok = 0;
			glGetShaderiv( s, GL_COMPILE_STATUS, &ok );
			if ( !ok ) {
				char log[4096];
				glGetShaderInfoLog( s, sizeof(log), NULL, log );
				fprintf( stderr, "shader error:\n%s\n", log );
				exit( 1 );
			}
			glAttachShader( p, s );
		}
		glLinkProgram( p );
		return p;
	}

	Tex make( GLint internal, GLenum fmt, GLenum type, int w, int h, const void *data = NULL ) {
		Tex t;
		t.w = w; t.h = h;
		glGenTextures( 1, &t.id );
		glBindTexture( GL_TEXTURE_2D, t.id );
		glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
		glTexImage2D( GL_TEXTURE_2D, 0, internal, w, h, 0, fmt, type, data );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		return t;
	}

	void init( int w, int h ) {
		initializeOpenGLFunctions();
		W = w; H = h;
		pLuma = compile( FS_LUMA ); pDown = compile( FS_DOWN2 ); pUp = compile( FS_UP ); pIter = compile( FS_ITER );
		pMedian = compile( FS_MEDIAN ); pInterp = compile( FS_INTERP ); pViz = compile( FS_VIZ );
		glGenVertexArrays( 1, &vao );
		glBindVertexArray( vao );
		glGenFramebuffers( 1, &fbo );
		glBindFramebuffer( GL_FRAMEBUFFER, fbo );

		int lw = w, lh = h;
		std::vector<std::pair<int,int>> sizes;
		do { sizes.push_back( { lw, lh } ); lw = ( lw + 1 ) / 2; lh = ( lh + 1 ) / 2; } while ( qMin( lw, lh ) >= 8 );
		levels = sizes.size();
		for ( int i = 0; i < 2; ++i ) {
			rgb[i] = make( GL_RGB8, GL_RGB, GL_UNSIGNED_BYTE, w, h );
			for ( auto &s : sizes )
				pyr[i].luma.push_back( make( GL_R16F, GL_RED, GL_FLOAT, s.first, s.second ) );
		}
		for ( FlowSet *fs : { &flowAB, &flowBA } )
			for ( auto &s : sizes )
				fs->lv.push_back( { make( GL_RG32F, GL_RG, GL_FLOAT, s.first, s.second ), make( GL_RG32F, GL_RG, GL_FLOAT, s.first, s.second ) } );
		out = make( GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h );
		fprintf( stderr, "%dx%d, %d levels of pyramid, flow down to level %d\n", w, h, levels, flowLevel );
	}

	void target( const Tex &t ) {
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.id, 0 );
		glViewport( 0, 0, t.w, t.h );
	}
	void bind( int unit, const Tex &t ) { glActiveTexture( GL_TEXTURE0 + unit ); glBindTexture( GL_TEXTURE_2D, t.id ); }
	void use( GLuint p ) { glUseProgram( p ); }
	void u1i( GLuint p, const char *n, int v ) { glUniform1i( glGetUniformLocation( p, n ), v ); }
	void u1f( GLuint p, const char *n, float v ) { glUniform1f( glGetUniformLocation( p, n ), v ); }
	void u2f( GLuint p, const char *n, float a, float b ) { glUniform2f( glGetUniformLocation( p, n ), a, b ); }
	void draw() { glDrawArrays( GL_TRIANGLES, 0, 3 ); }

	void upload( int which, const unsigned char *data ) {
		double sum = 0;
		long n = 0;
		for ( long i = 0; i < (long)W * H; i += 13, ++n )
			sum += 0.299 * data[i * 3] + 0.587 * data[i * 3 + 1] + 0.114 * data[i * 3 + 2];
		mean[which] = sum / n / 255.0;
		glBindTexture( GL_TEXTURE_2D, rgb[which].id );
		glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
		glTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, data );
		// the pyramid of grays
		use( pLuma );
		u1i( pLuma, "rgb", 0 );
		bind( 0, rgb[which] );
		target( pyr[which].luma[0] );
		draw();
		use( pDown );
		u1i( pDown, "src", 0 );
		for ( int l = 1; l < levels; ++l ) {
			bind( 0, pyr[which].luma[l - 1] );
			target( pyr[which].luma[l] );
			u2f( pDown, "dstSize", pyr[which].luma[l].w, pyr[which].luma[l].h );
			draw();
		}
	}

	// the flow which takes the picture "from" onto the picture "to", in pixels of the picture "from"
	void computeFlow( int from, int to, FlowSet &fl ) {
		int top = levels - 1;
		std::vector<int> fin( levels, 0 );
		for ( int l = top; l >= flowLevel; --l ) {
			int i = 0;
			if ( l == top ) {
				target( fl.lv[l][0] );
				glClearColor( 0, 0, 0, 0 );
				glClear( GL_COLOR_BUFFER_BIT );
			}
			else {
				use( pUp );
				u1i( pUp, "src", 0 );
				bind( 0, fl.lv[l + 1][fin[l + 1]] );
				target( fl.lv[l][0] );
				u2f( pUp, "dstSize", fl.lv[l][0].w, fl.lv[l][0].h );
				draw();
			}
			use( pIter );
			u1i( pIter, "flow", 0 ); u1i( pIter, "A", 1 ); u1i( pIter, "B", 2 );
			u1f( pIter, "alpha2", alpha2 );
			u1f( pIter, "off", meanComp ? mean[from] - mean[to] : 0.0f );
			bind( 1, pyr[from].luma[l] );
			bind( 2, pyr[to].luma[l] );
			int n = scaleIters ? iters << l : iters;
			for ( int it = 0; it < n; ++it ) {
				bind( 0, fl.lv[l][i] );
				target( fl.lv[l][1 - i] );
				draw();
				i = 1 - i;
			}
			use( pMedian );
			u1i( pMedian, "flow", 0 );
			bind( 0, fl.lv[l][i] );
			target( fl.lv[l][1 - i] );
			draw();
			i = 1 - i;
			fin[l] = i;
		}
		if ( flowLevel > 0 ) {
			use( pUp );
			u1i( pUp, "src", 0 );
			bind( 0, fl.lv[flowLevel][fin[flowLevel]] );
			target( fl.lv[0][0] );
			u2f( pUp, "dstSize", W, H );
			draw();
			fl.fin0 = 0;
		}
		else
			fl.fin0 = fin[0];
	}

	// the picture at the instant t (0 <= t < 1) between A and B, in buf (W * H * 3)
	void render( int a, int b, float t, unsigned char *buf ) {
		target( out );
		if ( viz ) {
			use( pViz );
			u1i( pViz, "fAB", 0 );
			u1f( pViz, "vizmax", vizmax );
			bind( 0, flowAB.result() );
		}
		else {
			use( pInterp );
			u1i( pInterp, "A", 0 ); u1i( pInterp, "B", 1 ); u1i( pInterp, "fAB", 2 ); u1i( pInterp, "fBA", 3 );
			u1f( pInterp, "t", t );
			u1f( pInterp, "k", 1.0f / ( sigma * sigma ) );
			bind( 0, rgb[a] ); bind( 1, rgb[b] ); bind( 2, flowAB.result() ); bind( 3, flowBA.result() );
		}
		draw();
		glPixelStorei( GL_PACK_ALIGNMENT, 1 );
		glReadPixels( 0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, buf );
	}
};

static bool readFrame( unsigned char *buf, size_t n )
{
	return fread( buf, 1, n, stdin ) == n;
}

int main( int argc, char **argv )
{
	if ( argc < 4 ) {
		fprintf( stderr, "usage: flowslowmo width height n [--iters N] [--alpha2 X] [--flowlevel L] [--sigma X] [--viz] [--vizmax X]\n" );
		return 1;
	}
	qputenv( "QT_QPA_PLATFORM", qgetenv( "QT_QPA_PLATFORM" ).isEmpty() ? QByteArray( "xcb" ) : qgetenv( "QT_QPA_PLATFORM" ) );
	QGuiApplication app( argc, argv );
	// Qt takes the locale of the user: a number is written 0.5 here, not 0,5
	setlocale( LC_NUMERIC, "C" );
	int w = atoi( argv[1] ), h = atoi( argv[2] ), n = atoi( argv[3] );
	Flow gl;
	for ( int i = 4; i < argc; ++i ) {
		std::string a = argv[i];
		if ( a == "--iters" && i + 1 < argc ) gl.iters = atoi( argv[++i] );
		else if ( a == "--alpha2" && i + 1 < argc ) gl.alpha2 = atof( argv[++i] );
		else if ( a == "--flowlevel" && i + 1 < argc ) gl.flowLevel = atoi( argv[++i] );
		else if ( a == "--sigma" && i + 1 < argc ) gl.sigma = atof( argv[++i] );
		else if ( a == "--vizmax" && i + 1 < argc ) gl.vizmax = atof( argv[++i] );
		else if ( a == "--viz" ) gl.viz = true;
		else if ( a == "--flatiters" ) gl.scaleIters = false;
		else if ( a == "--nomean" ) gl.meanComp = false;
		else { fprintf( stderr, "unknown option %s\n", argv[i] ); return 1; }
	}

	QSurfaceFormat fmt;
	fmt.setVersion( 3, 3 );
	fmt.setProfile( QSurfaceFormat::CoreProfile );
	QOpenGLContext ctx;
	ctx.setFormat( fmt );
	if ( !ctx.create() ) { fprintf( stderr, "no OpenGL 3.3 context\n" ); return 1; }
	QOffscreenSurface surface;
	surface.setFormat( ctx.format() );
	surface.create();
	if ( !ctx.makeCurrent( &surface ) ) { fprintf( stderr, "makeCurrent failed\n" ); return 1; }
	gl.init( w, h );
	if ( gl.flowLevel >= gl.levels ) gl.flowLevel = gl.levels - 1;

	size_t size = (size_t)w * h * 3;
	std::vector<unsigned char> in( size ), outbuf( size );
	if ( !readFrame( in.data(), size ) ) { fprintf( stderr, "no picture\n" ); return 1; }
	int a = 0, b = 1;
	gl.upload( a, in.data() );
	QElapsedTimer timer;
	timer.start();
	long pairs = 0;
	double tFlow = 0, tRender = 0;
	while ( readFrame( in.data(), size ) ) {
		qint64 t0 = timer.nsecsElapsed();
		gl.upload( b, in.data() );
		gl.computeFlow( a, b, gl.flowAB );
		gl.computeFlow( b, a, gl.flowBA );
		gl.glFinish();
		qint64 t1 = timer.nsecsElapsed();
		int count = gl.viz ? 1 : n;
		for ( int k = 0; k < count; ++k ) {
			gl.render( a, b, (float)k / n, outbuf.data() );
			fwrite( outbuf.data(), 1, size, stdout );
		}
		qint64 t2 = timer.nsecsElapsed();
		tFlow += ( t1 - t0 ) / 1e6; tRender += ( t2 - t1 ) / 1e6;
		if ( ++pairs % 25 == 0 )
			fprintf( stderr, "%ld pairs, flow %.1f ms, pictures %.1f ms (per pair)\n", pairs, tFlow / pairs, tRender / pairs );
		std::swap( a, b );
	}
	// the last picture, as it is
	if ( !gl.viz ) {
		gl.render( a, a, 0.0f, outbuf.data() );
		fwrite( outbuf.data(), 1, size, stdout );
	}
	fflush( stdout );
	fprintf( stderr, "done: %ld pairs, flow %.1f ms, pictures %.1f ms (per pair)\n", pairs, pairs ? tFlow / pairs : 0, pairs ? tRender / pairs : 0 );
	return 0;
}
