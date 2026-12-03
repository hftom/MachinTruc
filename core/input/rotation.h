#ifndef ROTATION_H
#define ROTATION_H

#include <math.h>
#include <stdlib.h>

extern "C" {
	#include <libavformat/avformat.h>
	#include <libavutil/display.h>
}



// Clockwise rotation, in degrees (0, 90, 180 or 270), to apply to the frames
// of a video stream to display them. Phones record it as a display matrix,
// older files as a "rotate" tag. Mirroring is ignored.
static inline int videoRotation( const AVStream *stream )
{
	double clockwise = 0;
	const AVPacketSideData *side = av_packet_side_data_get( stream->codecpar->coded_side_data,
		stream->codecpar->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX );
	if ( side && side->size >= 9 * sizeof(int32_t) ) {
		// the angle of the matrix is counterclockwise
		double angle = av_display_rotation_get( (const int32_t*)side->data );
		if ( !isnan( angle ) )
			clockwise = -angle;
	}
	else {
		AVDictionaryEntry *tag = av_dict_get( stream->metadata, "rotate", NULL, 0 );
		if ( tag )
			clockwise = atof( tag->value );
	}

	int quarter = (int)floor( clockwise / 90.0 + 0.5 ) % 4;
	return (quarter < 0 ? quarter + 4 : quarter) * 90;
}

#endif //ROTATION_H
