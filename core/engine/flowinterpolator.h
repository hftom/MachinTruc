#ifndef FLOWINTERPOLATOR_H
#define FLOWINTERPOLATOR_H

#include <QString>
#include <QOpenGLContext>
#include <vector>
#include <array>

class Frame;



// The picture between the two pictures of a Frame made by Frame::pairVideo, from the motion which takes one to the other.
//
// The optical flow between the two (both ways) is found on the GPU, on the gray of the pictures: a Horn-Schunck scheme on a pyramid,
// a few warped iterations by level, the flow filtered by a median between levels. The picture at the moment w between them is
// made by taking each of its points from both pictures, moved along the flow brought to that moment; where the flows of the
// two disagree (what is hidden in one of the pictures) the point comes from the one which can be trusted.
//
// What is given back is a texture of the colors as they are in the pictures (the matrix of their YCbCr and their range applied, not
// their gamma), which the chain of the composer takes as the picture, with the format of the colors of the pictures.
//
// Needs GL 3.3 and the context of the composer: use an object in one context only, and delete it with that context current.
// Nothing is created before the first picture. The flow of a pair is kept, as are the pictures of the last one: the pictures between
// the same two cost the flow only once, and the next pair, which begins with the second picture of this one, uploads only a picture.
class FlowInterpolator
{
public:
	FlowInterpolator();
	~FlowInterpolator();

	// The texture of the picture between those of the frame, at its flowWeight; 0 when it cannot be made.
	unsigned int render( Frame *f );

	// the flow is found at the size of the pictures divided by 2^level, 0 for the full size; by default as it comes of the size
	void setFlowLevel( int level ) { forcedLevel = level; }
	// iterations of the finest level (each coarser level has twice those of the finer one), and how much the flow is smooth (the bigger, the smoother)
	void setIterations( int n ) { iterations = n; }
	void setSmoothness( float alpha2 ) { smoothness = alpha2; }

	static bool supports( Frame *f );
	// how many pictures have been made, by all the objects (for the tests)
	static int made() { return count; }

private:
	static int count;
	struct Tex { unsigned int id = 0; int w = 0, h = 0; };
	struct Pic {
		quint32 key = 0;
		QString provider;
		Tex planes[3];
		std::vector<Tex> luma;
		// the mean gray: the top of the pyramid brought down to a point
		std::vector<Tex> mean;
	};
	struct FlowSet {
		std::vector<std::array<Tex, 2>> lv;
		int fin0 = 0;
	};

	bool init();
	bool setup( Frame *f );
	void freeAll();
	void upload( Pic &pic, const unsigned char *data );
	void computeFlow( Pic &from, Pic &to, FlowSet &fl );
	Tex make( int internal, int format, int type, int w, int h );
	void destroy( Tex &t );

	QOpenGLContext *owner;
	bool failed;
	unsigned int pLuma, pDown, pUp, pIter, pMedian, pInterp, vao, fbo;
	Pic pics[2];
	FlowSet flowAB, flowBA;
	Tex out;
	int levels, flowLevel;
	int forcedLevel, iterations;
	float smoothness;
	// what the textures are for
	int width, height, chromaWidth, chromaHeight, bits, type;
	// the pair of the flow which is there
	quint32 flowKeyA, flowKeyB;
	QString flowProvider;
};

#endif // FLOWINTERPOLATOR_H
