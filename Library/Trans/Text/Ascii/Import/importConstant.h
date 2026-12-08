/*
 * importConstant.h -- after importConstant.def: the page the import
 * sets up for the text (PageSetupInfo).
 */
#ifndef __IMPORTCONSTANT_H
#define __IMPORTCONSTANT_H

#define POINTS_PER_INCH		72

/* 1 inch left/right margins */
#define DEFAULT_LEFT_MARGIN	POINTS_PER_INCH
#define DEFAULT_RIGHT_MARGIN	DEFAULT_LEFT_MARGIN

/* 1 inch top/bottom margins */
#define DEFAULT_TOP_MARGIN	POINTS_PER_INCH
#define DEFAULT_BOTTOM_MARGIN	DEFAULT_TOP_MARGIN

/* Default page is 8.5 x 11 inches */
#define DEFAULT_PAGE_WIDTH	(POINTS_PER_INCH * 17 / 2)
#define DEFAULT_PAGE_HEIGHT	(POINTS_PER_INCH * 11)

#endif /* __IMPORTCONSTANT_H */
