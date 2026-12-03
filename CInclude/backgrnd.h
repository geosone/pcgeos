/***********************************************************************
 * backgrnd.h -- after Include/backgrnd.def: the background files of the
 * fields (PUBDATA\BACKGRND, [ui] background).
 *
 * A background file is a VM file with the token "BKGD" and protocol
 * BG_PROTO_MAJOR.BG_PROTO_MINOR (or a later minor). Its map block is a
 * FieldBGMapBlock; for FBGFT_STANDARD_GSTRING, the first block of a VM
 * GString follows it.
 ***********************************************************************/
#ifndef __BACKGRND_H
#define __BACKGRND_H

#define BG_PROTO_MAJOR		1
#define BG_PROTO_MINOR		0

typedef word FieldBGFormatType;
/* just a standard graphics string */
#define FBGFT_STANDARD_GSTRING	0
/* (not supported) */
#define FBGFT_BITMAP_SLICES	1

typedef struct {
    word		FBGMB_width;	/* the picture's width */
    word		FBGMB_height;	/* its height */
    word		FBGMB_xOffset;	/* where it is drawn from */
    word		FBGMB_yOffset;
    FieldBGFormatType	FBGMB_type;
    /* FBGFT_STANDARD_GSTRING: the first VM block of the GString */
    word		FBGMB_data;
} FieldBGMapBlock;

/* the strings of the .ini file */
#define BACKGROUND_DIR		"BACKGRND"
#define BACKGROUND_CATEGORY	"ui"
#define BACKGROUND_NAME_KEY	"background"
#define BACKGROUND_ATTR_KEY	"backgroundattr"
#define BACKGROUND_COLOR_KEY	"backgroundcolor"

#endif
