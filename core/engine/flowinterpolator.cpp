#include <epoxy/gl.h>

#include "engine/flowinterpolator.h"
#include "engine/frame.h"

#include <QDebug>
#include <algorithm>



// The pyramid goes down until its smaller side is under this many points. The scheme finds a motion of about a point at a level,
// so the top of the pyramid sets the biggest motion which can be found: a quarter of the width of the picture or so at 8, where
// it was a third of that with 24.
static const int MINLEVEL = 8;

static const char *VS = R"(#version 330 core
void main() {
	vec2 p = vec2( ( gl_VertexID << 1 ) & 2, gl_VertexID & 2 );
	gl_Position = vec4( p * 2.0 - 1.0, 0.0, 1.0 );
})";

// the gray of a plane of the picture, between 0 and 1 whatever the bits
static const char *FS_LUMA = R"(#version 330 core
uniform sampler2D plane;
uniform float norm;
out float o;
void main() {
	o = texelFetch( plane, ivec2( gl_FragCoord.xy ), 0 ).r * norm;
})";

// half size, from a smoothed picture: the point is between four of the source, and the 3x3 of linear reads around it make the
// weights 1 3 3 1 along each axis. Without that the coarse levels are aliased: what is thinner than two points is a
// different picture at each level, and the scheme, which follows what the pictures have in common, loses the big motions.
static const char *FS_DOWN = R"(#version 330 core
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

// One step of the scheme of Horn and Schunck, at the size of a level: the flow is the average of the ones around it, moved so that the
// second picture, brought back along it, looks like the first.
static const char *FS_ITER = R"(#version 330 core
// the difference of flow, in points of the level, under which two neighbours are taken for the same motion
#define EDGE 1.0
uniform sampler2D flow, A, B, meanA, meanB;
uniform float alpha2;
out vec2 o;
void main() {
	// the motion is found on pictures of the same mean gray: a picture lighter as a whole (a change of exposure) would
	// otherwise be taken for a motion along the gradients of the other
	float off = texture( meanA, vec2( 0.5 ) ).r - texture( meanB, vec2( 0.5 ) ).r;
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

// the median of the flow around each point, for each of its two numbers: what the scheme gets wrong in one point does not stay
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
uniform sampler2D Ay, Au, Av, By, Bu, Bv, fAB, fBA;
uniform float t, k, codeScale;
// the black and the range of the gray, the middle and the range of the colors, in the numbers of the pictures
uniform vec4 levels;
// the weights of red and blue in the gray
uniform vec2 kk;
out vec4 o;
void main() {
	vec2 px = 1.0 / vec2( textureSize( fAB, 0 ) );
	vec2 uv = gl_FragCoord.xy * px;
	vec3 c;
	if ( t < 1.0 / 256.0 )
		c = vec3( texture( Ay, uv ).r, texture( Au, uv ).r, texture( Av, uv ).r );
	else {
		vec2 f01 = texture( fAB, uv ).xy, f10 = texture( fBA, uv ).xy;
		// the flows from the moment t to both pictures, from the two flows between them (Jiang et al.)
		vec2 ft0 = -( 1.0 - t ) * t * f01 + t * t * f10;
		vec2 ft1 = ( 1.0 - t ) * ( 1.0 - t ) * f01 - t * ( 1.0 - t ) * f10;
		vec2 y0 = uv + ft0 * px, y1 = uv + ft1 * px;
		vec3 c0 = vec3( texture( Ay, y0 ).r, texture( Au, y0 ).r, texture( Av, y0 ).r );
		vec3 c1 = vec3( texture( By, y1 ).r, texture( Bu, y1 ).r, texture( Bv, y1 ).r );
		// a point of A which goes to B and comes back where it was: its flow can be trusted
		vec2 g01 = texture( fAB, y0 ).xy;
		vec2 g10 = texture( fBA, y0 + g01 * px ).xy;
		float e0 = length( g01 + g10 );
		vec2 h10 = texture( fBA, y1 ).xy;
		vec2 h01 = texture( fAB, y1 + h10 * px ).xy;
		float e1 = length( h10 + h01 );
		float w0 = ( 1.0 - t ) * exp( -e0 * e0 * k ), w1 = t * exp( -e1 * e1 * k );
		float w = w0 + w1;
		c = w > 1e-4 ? ( c0 * w0 + c1 * w1 ) / w : mix( c0, c1, t );
	}
	c *= codeScale;
	float y = ( c.x - levels.x ) / levels.y;
	float cb = ( c.y - levels.z ) / levels.w, cr = ( c.z - levels.z ) / levels.w;
	float r = y + 2.0 * ( 1.0 - kk.x ) * cr;
	float b = y + 2.0 * ( 1.0 - kk.y ) * cb;
	float g = ( y - kk.x * r - kk.y * b ) / ( 1.0 - kk.x - kk.y );
	o = vec4( clamp( vec3( r, g, b ), 0.0, 1.0 ), 1.0 );
})";



namespace {

// What the composer has set in the context and expects to find again: a chain of Movit takes what it needs, but
// not what it does not know it has been left with.
struct GLState
{
	GLint drawFbo, readFbo, program, vao, activeTexture, unpackBuffer, viewport[4];
	GLint textures[10];
	GLboolean blend, depth, scissor, cull, stencil;

	void save() {
		glGetIntegerv( GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo );
		glGetIntegerv( GL_READ_FRAMEBUFFER_BINDING, &readFbo );
		glGetIntegerv( GL_CURRENT_PROGRAM, &program );
		glGetIntegerv( GL_VERTEX_ARRAY_BINDING, &vao );
		glGetIntegerv( GL_ACTIVE_TEXTURE, &activeTexture );
		glGetIntegerv( GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackBuffer );
		glGetIntegerv( GL_VIEWPORT, viewport );
		for ( int i = 0; i < 10; ++i ) {
			glActiveTexture( GL_TEXTURE0 + i );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &textures[i] );
		}
		blend = glIsEnabled( GL_BLEND );
		depth = glIsEnabled( GL_DEPTH_TEST );
		scissor = glIsEnabled( GL_SCISSOR_TEST );
		cull = glIsEnabled( GL_CULL_FACE );
		stencil = glIsEnabled( GL_STENCIL_TEST );
	}

	void restore() {
		for ( int i = 0; i < 10; ++i ) {
			glActiveTexture( GL_TEXTURE0 + i );
			glBindTexture( GL_TEXTURE_2D, textures[i] );
		}
		glActiveTexture( activeTexture );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, unpackBuffer );
		glBindFramebuffer( GL_DRAW_FRAMEBUFFER, drawFbo );
		glBindFramebuffer( GL_READ_FRAMEBUFFER, readFbo );
		glUseProgram( program );
		glBindVertexArray( vao );
		glViewport( viewport[0], viewport[1], viewport[2], viewport[3] );
		blend ? glEnable( GL_BLEND ) : glDisable( GL_BLEND );
		depth ? glEnable( GL_DEPTH_TEST ) : glDisable( GL_DEPTH_TEST );
		scissor ? glEnable( GL_SCISSOR_TEST ) : glDisable( GL_SCISSOR_TEST );
		cull ? glEnable( GL_CULL_FACE ) : glDisable( GL_CULL_FACE );
		stencil ? glEnable( GL_STENCIL_TEST ) : glDisable( GL_STENCIL_TEST );
	}
};

}



static GLuint compile( const char *fs )
{
	GLuint p = glCreateProgram();
	for ( int i = 0; i < 2; ++i ) {
		GLuint s = glCreateShader( i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER );
		const char *src = i ? fs : VS;
		glShaderSource( s, 1, &src, NULL );
		glCompileShader( s );
		GLint ok = 0;
		glGetShaderiv( s, GL_COMPILE_STATUS, &ok );
		if ( !ok ) {
			char log[2048];
			glGetShaderInfoLog( s, sizeof(log), NULL, log );
			qWarning() << "FlowInterpolator: shader:" << log;
			glDeleteShader( s );
			glDeleteProgram( p );
			return 0;
		}
		glAttachShader( p, s );
		glDeleteShader( s );
	}
	glLinkProgram( p );
	GLint ok = 0;
	glGetProgramiv( p, GL_LINK_STATUS, &ok );
	if ( !ok ) {
		glDeleteProgram( p );
		return 0;
	}
	return p;
}



static void u1i( GLuint p, const char *n, int v ) { glUniform1i( glGetUniformLocation( p, n ), v ); }
static void u1f( GLuint p, const char *n, float v ) { glUniform1f( glGetUniformLocation( p, n ), v ); }
static void u2f( GLuint p, const char *n, float a, float b ) { glUniform2f( glGetUniformLocation( p, n ), a, b ); }
static void u4f( GLuint p, const char *n, float a, float b, float c, float d ) { glUniform4f( glGetUniformLocation( p, n ), a, b, c, d ); }
static void bindTex( int unit, unsigned int id ) { glActiveTexture( GL_TEXTURE0 + unit ); glBindTexture( GL_TEXTURE_2D, id ); }
static void draw() { glDrawArrays( GL_TRIANGLES, 0, 3 ); }



int FlowInterpolator::count = 0;



FlowInterpolator::FlowInterpolator()
	: owner( NULL ),
	failed( false ),
	pLuma( 0 ), pDown( 0 ), pUp( 0 ), pIter( 0 ), pMedian( 0 ), pInterp( 0 ), vao( 0 ), fbo( 0 ),
	levels( 0 ), flowLevel( 0 ),
	forcedLevel( -1 ), iterations( 24 ), smoothness( 0.01f ),
	width( 0 ), height( 0 ), chromaWidth( 0 ), chromaHeight( 0 ), bits( 0 ), type( 0 ),
	flowKeyA( 0 ), flowKeyB( 0 )
{
}



FlowInterpolator::~FlowInterpolator()
{
	// what belongs to a context is deleted with it, which is not necessarily the one which is current
	QOpenGLContext *cur = QOpenGLContext::currentContext();
	if ( !owner || !cur )
		return;
	if ( cur == owner || QOpenGLContext::areSharing( cur, owner ) ) {
		freeAll();
		if ( cur == owner ) {
			GLuint progs[] = { pLuma, pDown, pUp, pIter, pMedian, pInterp };
			for ( GLuint p : progs )
				if ( p )
					glDeleteProgram( p );
			if ( vao )
				glDeleteVertexArrays( 1, &vao );
			if ( fbo )
				glDeleteFramebuffers( 1, &fbo );
		}
	}
}



bool FlowInterpolator::supports( Frame *f )
{
	return f && f->isFlow() && f->getBuffer() && ( f->type() == Frame::YUV420P || f->type() == Frame::YUV422P || f->type() == Frame::YUV444P );
}



bool FlowInterpolator::init()
{
	if ( owner )
		return true;
	if ( failed )
		return false;
	pLuma = compile( FS_LUMA ); pDown = compile( FS_DOWN ); pUp = compile( FS_UP ); pIter = compile( FS_ITER );
	pMedian = compile( FS_MEDIAN ); pInterp = compile( FS_INTERP );
	if ( !pLuma || !pDown || !pUp || !pIter || !pMedian || !pInterp ) {
		failed = true;
		return false;
	}
	glGenVertexArrays( 1, &vao );
	glGenFramebuffers( 1, &fbo );
	owner = QOpenGLContext::currentContext();
	return true;
}



FlowInterpolator::Tex FlowInterpolator::make( int internal, int format, int ttype, int w, int h )
{
	Tex t;
	t.w = w;
	t.h = h;
	glGenTextures( 1, &t.id );
	glBindTexture( GL_TEXTURE_2D, t.id );
	glTexImage2D( GL_TEXTURE_2D, 0, internal, w, h, 0, format, ttype, NULL );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	return t;
}



void FlowInterpolator::destroy( Tex &t )
{
	if ( t.id )
		glDeleteTextures( 1, &t.id );
	t = Tex();
}



void FlowInterpolator::freeAll()
{
	for ( Pic &p : pics ) {
		for ( Tex &t : p.planes )
			destroy( t );
		for ( Tex &t : p.luma )
			destroy( t );
		p.luma.clear();
		for ( Tex &t : p.mean )
			destroy( t );
		p.mean.clear();
		p.key = 0;
	}
	for ( FlowSet *fs : { &flowAB, &flowBA } ) {
		for ( auto &pair : fs->lv )
			for ( Tex &t : pair )
				destroy( t );
		fs->lv.clear();
	}
	destroy( out );
	flowKeyA = flowKeyB = 0;
	width = height = 0;
}



// the textures for the pictures of this kind
bool FlowInterpolator::setup( Frame *f )
{
	int w = f->profile.getVideoWidth(), h = f->profile.getVideoHeight();
	if ( w < 16 || h < 16 )
		return false;
	if ( w == width && h == height && f->type() == type && f->bitDepth == bits )
		return true;
	freeAll();
	width = w;
	height = h;
	type = f->type();
	bits = f->bitDepth;
	// as the chain of Movit reads them
	chromaWidth = type == Frame::YUV444P ? w : w / 2;
	chromaHeight = type == Frame::YUV420P ? h / 2 : h;

	std::vector<std::pair<int,int>> sizes;
	int lw = w, lh = h;
	do {
		sizes.push_back( { lw, lh } );
		lw = ( lw + 1 ) / 2;
		lh = ( lh + 1 ) / 2;
	} while ( std::min( lw, lh ) >= MINLEVEL );
	levels = sizes.size();
	flowLevel = forcedLevel >= 0 ? forcedLevel : ( (double)w * h > 2.5e6 ? 1 : 0 );
	flowLevel = std::min( flowLevel, levels - 1 );

	bool wide = bits > 8;
	int internal = wide ? GL_R16 : GL_R8, ttype = wide ? GL_UNSIGNED_SHORT : GL_UNSIGNED_BYTE;
	for ( Pic &p : pics ) {
		p.planes[0] = make( internal, GL_RED, ttype, w, h );
		p.planes[1] = make( internal, GL_RED, ttype, chromaWidth, chromaHeight );
		p.planes[2] = make( internal, GL_RED, ttype, chromaWidth, chromaHeight );
		for ( auto &s : sizes )
			p.luma.push_back( make( GL_R16F, GL_RED, GL_FLOAT, s.first, s.second ) );
		int mw = sizes.back().first, mh = sizes.back().second;
		while ( mw > 1 || mh > 1 ) {
			mw = ( mw + 1 ) / 2;
			mh = ( mh + 1 ) / 2;
			p.mean.push_back( make( GL_R16F, GL_RED, GL_FLOAT, mw, mh ) );
		}
	}
	for ( FlowSet *fs : { &flowAB, &flowBA } )
		for ( auto &s : sizes )
			fs->lv.push_back( { make( GL_RG32F, GL_RG, GL_FLOAT, s.first, s.second ), make( GL_RG32F, GL_RG, GL_FLOAT, s.first, s.second ) } );
	out = make( GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h );
	return true;
}



void FlowInterpolator::upload( Pic &pic, const unsigned char *data )
{
	int bytes = bits > 8 ? 2 : 1;
	GLenum ttype = bits > 8 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_BYTE;
	glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
	size_t offset = 0;
	for ( int i = 0; i < 3; ++i ) {
		const Tex &t = pic.planes[i];
		glBindTexture( GL_TEXTURE_2D, t.id );
		glTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, t.w, t.h, GL_RED, ttype, data + offset );
		offset += (size_t)t.w * t.h * bytes;
	}
	// the pyramid of grays
	glUseProgram( pLuma );
	u1i( pLuma, "plane", 0 );
	u1f( pLuma, "norm", bits > 8 ? 65535.0f / ( ( 1 << bits ) - 1 ) : 1.0f );
	bindTex( 0, pic.planes[0].id );
	glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pic.luma[0].id, 0 );
	glViewport( 0, 0, pic.luma[0].w, pic.luma[0].h );
	draw();
	glUseProgram( pDown );
	u1i( pDown, "src", 0 );
	for ( int l = 1; l < levels; ++l ) {
		bindTex( 0, pic.luma[l - 1].id );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pic.luma[l].id, 0 );
		glViewport( 0, 0, pic.luma[l].w, pic.luma[l].h );
		u2f( pDown, "dstSize", pic.luma[l].w, pic.luma[l].h );
		draw();
	}
	// down to one point
	for ( size_t m = 0; m < pic.mean.size(); ++m ) {
		bindTex( 0, m ? pic.mean[m - 1].id : pic.luma[levels - 1].id );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pic.mean[m].id, 0 );
		glViewport( 0, 0, pic.mean[m].w, pic.mean[m].h );
		u2f( pDown, "dstSize", pic.mean[m].w, pic.mean[m].h );
		draw();
	}
}



// the flow which takes the picture "from" onto the picture "to", in pixels of the picture "from"
void FlowInterpolator::computeFlow( Pic &from, Pic &to, FlowSet &fl )
{
	int top = levels - 1;
	std::vector<int> fin( levels, 0 );
	auto target = [this]( const Tex &t ) {
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.id, 0 );
		glViewport( 0, 0, t.w, t.h );
	};
	for ( int l = top; l >= flowLevel; --l ) {
		int i = 0;
		if ( l == top ) {
			target( fl.lv[l][0] );
			glClearColor( 0, 0, 0, 0 );
			glClear( GL_COLOR_BUFFER_BIT );
		}
		else {
			glUseProgram( pUp );
			u1i( pUp, "src", 0 );
			bindTex( 0, fl.lv[l + 1][fin[l + 1]].id );
			target( fl.lv[l][0] );
			u2f( pUp, "dstSize", fl.lv[l][0].w, fl.lv[l][0].h );
			draw();
		}
		glUseProgram( pIter );
		u1i( pIter, "flow", 0 ); u1i( pIter, "A", 1 ); u1i( pIter, "B", 2 ); u1i( pIter, "meanA", 3 ); u1i( pIter, "meanB", 4 );
		u1f( pIter, "alpha2", smoothness );
		bindTex( 1, from.luma[l].id );
		bindTex( 2, to.luma[l].id );
		// a picture of one point has no mean to bring down: its own gray
		bindTex( 3, from.mean.empty() ? from.luma.back().id : from.mean.back().id );
		bindTex( 4, to.mean.empty() ? to.luma.back().id : to.mean.back().id );
		// the coarser the level, the more iterations: they cost almost nothing there, and it is there that the big motions are found
		int n = iterations << l;
		for ( int it = 0; it < n; ++it ) {
			bindTex( 0, fl.lv[l][i].id );
			target( fl.lv[l][1 - i] );
			draw();
			i = 1 - i;
		}
		glUseProgram( pMedian );
		u1i( pMedian, "flow", 0 );
		bindTex( 0, fl.lv[l][i].id );
		target( fl.lv[l][1 - i] );
		draw();
		i = 1 - i;
		fin[l] = i;
	}
	if ( flowLevel > 0 ) {
		glUseProgram( pUp );
		u1i( pUp, "src", 0 );
		bindTex( 0, fl.lv[flowLevel][fin[flowLevel]].id );
		target( fl.lv[0][0] );
		u2f( pUp, "dstSize", width, height );
		draw();
		fl.fin0 = 0;
	}
	else
		fl.fin0 = fin[0];
}



unsigned int FlowInterpolator::render( Frame *f )
{
	if ( failed || !supports( f ) || !QOpenGLContext::currentContext() )
		return 0;
	GLState state;
	state.save();
	unsigned int result = 0;
	if ( init() && setup( f ) ) {
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, 0 );
		glDisable( GL_BLEND );
		glDisable( GL_DEPTH_TEST );
		glDisable( GL_SCISSOR_TEST );
		glDisable( GL_CULL_FACE );
		glDisable( GL_STENCIL_TEST );
		glBindVertexArray( vao );
		glBindFramebuffer( GL_FRAMEBUFFER, fbo );

		// the pictures: those of the last pair which are still wanted stay
		size_t size = Frame::videoSize( (Frame::DataType)type, width, height, bits );
		auto find = [&]( quint32 key ) -> Pic* {
			for ( Pic &p : pics )
				if ( p.key == key && p.provider == f->mmiProvider )
					return &p;
			return NULL;
		};
		Pic *a = find( f->flowA ), *b = find( f->flowB );
		if ( !a )
			a = ( b == &pics[0] ) ? &pics[1] : &pics[0];
		if ( !b )
			b = ( a == &pics[0] ) ? &pics[1] : &pics[0];
		if ( a->key != f->flowA || a->provider != f->mmiProvider ) {
			upload( *a, f->data() );
			a->key = f->flowA;
			a->provider = f->mmiProvider;
		}
		if ( b->key != f->flowB || b->provider != f->mmiProvider ) {
			upload( *b, f->data() + size );
			b->key = f->flowB;
			b->provider = f->mmiProvider;
		}

		if ( flowKeyA != f->flowA || flowKeyB != f->flowB || flowProvider != f->mmiProvider ) {
			computeFlow( *a, *b, flowAB );
			computeFlow( *b, *a, flowBA );
			flowKeyA = f->flowA;
			flowKeyB = f->flowB;
			flowProvider = f->mmiProvider;
		}

		// the colors: how the numbers of the planes make red, green and blue
		bool full = f->profile.getVideoColorFullRange();
		double kr = 0.2126, kb = 0.0722;
		switch ( f->profile.getVideoColorSpace() ) {
			case Profile::SPC_601_625:
			case Profile::SPC_601_525:
				kr = 0.299;
				kb = 0.114;
				break;
			default:
				break;
		}
		int shift = bits - 8;
		float maxCode = ( 1 << bits ) - 1;
		float yoff = full ? 0 : 16 << shift, yrange = full ? maxCode : 219 << shift;
		float coff = 128 << shift, crange = full ? maxCode : 224 << shift;
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, out.id, 0 );
		glViewport( 0, 0, width, height );
		glUseProgram( pInterp );
		const char *names[] = { "Ay", "Au", "Av", "By", "Bu", "Bv", "fAB", "fBA" };
		for ( int i = 0; i < 8; ++i )
			u1i( pInterp, names[i], i );
		for ( int i = 0; i < 3; ++i ) {
			bindTex( i, a->planes[i].id );
			bindTex( 3 + i, b->planes[i].id );
		}
		bindTex( 6, flowAB.lv[0][flowAB.fin0].id );
		bindTex( 7, flowBA.lv[0][flowBA.fin0].id );
		u1f( pInterp, "t", f->flowWeight );
		u1f( pInterp, "k", 1.0f );
		u1f( pInterp, "codeScale", bits > 8 ? 65535.0f : 255.0f );
		u4f( pInterp, "levels", yoff, yrange, coff, crange );
		u2f( pInterp, "kk", kr, kb );
		draw();
		result = out.id;
		++count;
	}
	state.restore();
	return result;
}
