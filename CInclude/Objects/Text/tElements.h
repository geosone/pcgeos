/***********************************************************************
 * tElements.h -- Port32: the text element macros of generic.uih in C,
 * for the element and run arrays a .ui file or an asm data template
 * writes (Port32/ABI.md 13bz): a chunk of an array is a structure of
 * the DOS16 bytes (packed): the array header, for an array of
 * variable-sized elements the offset table (offsets from the chunk's
 * start, the asm's "word X_n - X_base"), then the elements.  The
 * macros use the types and constants of Objects/vTextC.goh; include
 * this file after it.
 ***********************************************************************/
#ifndef __TELEMENTS_H
#define __TELEMENTS_H

/* one reference (the asm's <<<1, 0>>>) */
#define ONE_REF		{ { 1, 0 } }

/* ElementArrayHeader <<count, size, 0, headerSize>, EA_FREE_LIST_TERMINATOR> */
#define EA_HEADER(count, size, hsize) \
	{ { (count), (size), 0, (hsize) }, EA_FREE_LIST_TERMINATOR }

/* the offset of element n of a template structure (the offset table's
 * entries) */
#define ELEMENT_OFFSET(type, field, n) \
	((word) (offsetof(type, field) + (n) * sizeof(((type *) 0)->field[0])))

/* TextElementArrayHeader <<<count, size, 0, size TEAH>, EA_FREE...>,
 * type, 0> (ELEMENT_ARRAY_HEADER; size 0: PARA_ATTR_ELEMENT_ARRAY_HEADER,
 * variable-sized elements) */
#define TEXT_ELEMENT_ARRAY_HEADER(type, size, count) \
    { EA_HEADER((count), (size), sizeof(TextElementArrayHeader)), (type), 0 }

/* CHAR_ATTR_SS_FONT_SIZE_STYLE_COLOR(ss, ref, font, psize, tstyle,
 * color) */
#define CHAR_ATTR_SS_FONT_SIZE_STYLE_COLOR(ss, ref, font, psize, tstyle, \
					   color) \
    { .VTCA_meta = { .SSEH_meta = { { (ref), 0 } }, .SSEH_style = (ss) }, \
      .VTCA_fontID = (font), \
      .VTCA_pointSize = { .WBF_frac = 0, .WBF_int = (psize) }, \
      .VTCA_textStyles = (tstyle), \
      .VTCA_color = { (color), CF_INDEX, 0, 0 }, \
      .VTCA_trackKerning = 0, \
      .VTCA_fontWeight = FWI_MEDIUM, \
      .VTCA_fontWidth = FW_NORMAL, \
      .VTCA_extendedStyles = 0, \
      .VTCA_grayScreen = SDM_100, \
      .VTCA_pattern = { 0, 0 }, \
      .VTCA_bgColor = { C_WHITE, CF_INDEX, 0, 0 }, \
      .VTCA_bgGrayScreen = SDM_0, \
      .VTCA_bgPattern = { 0, 0 }, \
      .VTCA_reserved = { 0 } }

/* PARA_ATTR_SS_JUST_LEFT_RIGHT_PARA_TABS(ss, ref, just, left, right,
 * para, deftabs, tabs) (the records' defaults: tCommon.def) */
#define PARA_ATTR_SS_JUST_LEFT_RIGHT_PARA_TABS(ss, ref, just, left, right, \
					       para, deftabs, tabs) \
    { .VTPA_meta = { .SSEH_meta = { { (ref), 0 } }, .SSEH_style = (ss) }, \
      .VTPA_borderFlags = SA_TOP_LEFT << VTPBF_ANCHOR_OFFSET, \
      .VTPA_borderColor = { C_BLACK, CF_INDEX, 0, 0 }, \
      .VTPA_attributes = (just) << VTPAA_JUSTIFICATION_OFFSET, \
      .VTPA_leftMargin = (left), \
      .VTPA_rightMargin = (right), \
      .VTPA_paraMargin = (para), \
      .VTPA_lineSpacing = 0x0100,		/* BBFixed <0, 1> */ \
      .VTPA_leading = 0, \
      .VTPA_spaceOnTop = 0, \
      .VTPA_spaceOnBottom = 0, \
      .VTPA_bgColor = { C_WHITE, CF_INDEX, 0, 0 }, \
      .VTPA_numberOfTabs = (tabs), \
      .VTPA_borderWidth = 1 * 8, \
      .VTPA_borderSpacing = 2 * 8, \
      .VTPA_borderShadow = 1 * 8, \
      .VTPA_borderGrayScreen = SDM_100, \
      .VTPA_bgGrayScreen = SDM_0, \
      .VTPA_borderPattern = { 0, 0 }, \
      .VTPA_bgPattern = { 0, 0 }, \
      .VTPA_defaultTabs = (deftabs), \
      .VTPA_startingParaNumber = VIS_TEXT_DEFAULT_STARTING_NUMBER, \
      .VTPA_prependChars = { 0, 0, 0, 0 }, \
      .VTPA_hyphenationInfo = VIS_TEXT_DEFAULT_HYPHENATION, \
      .VTPA_keepInfo = 0, \
      .VTPA_dropCapInfo = VIS_TEXT_DEFAULT_DROP_CAP, \
      .VTPA_nextStyle = CA_NULL_ELEMENT, \
      .VTPA_language = SL_ENGLISH, \
      .VTPA_reserved = { 0 } }

/*
 * The run arrays of a .ui file (RUN_ARRAY_HEADER, TRAE_ALL, TRAE_END,
 * GRAPHIC_ELEMENT_ARRAY_HEADER of generic.uih), as uic -g passes their
 * values: the header and its runs as the bytes of one chunk
 * (little-endian, the 5-byte runs of DOS16), an element array header
 * alone as its structure.
 */
#define GOC_TextRunArrayHeader(count, size, cur, offset, vmBlock, elements) \
    GOC_WORD(count), GOC_WORD(size), GOC_WORD(cur), GOC_WORD(offset), \
    GOC_WORD(vmBlock), GOC_WORD(GOCR_SCHUNK(elements))
#define GOC_TextRunArrayElement(low, high, token) \
    GOC_WORD(low), ((high) & 0xff), GOC_WORD(token)
#define GOC_TextElementArrayHeader(count, size, cur, offset, freePtr, \
				   type, unused) \
    { { { (count), (size), (cur), (offset) }, (freePtr) }, (type), (unused) }

#endif /* __TELEMENTS_H */
