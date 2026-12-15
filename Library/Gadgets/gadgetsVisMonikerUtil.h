/* gadgetsVisMonikerUtil.def: the vis-moniker utility routines the
 * battery indicator uses */
#ifndef _GADGETS_VISMONIKERUTIL_H_
#define _GADGETS_VISMONIKERUTIL_H_

/* a field of a multi-field vis moniker */
typedef struct {
    byte	VMFT_width;	/* 0 if VMFT_ptr is a bitmap */
    void	*VMFT_ptr;	/* points to string or bitmap */
} VisMonikerFieldText;

extern GStateHandle CreateGStringForVisualMoniker(MemHandle *block,
						  ChunkHandle *chunk);
extern optr CreateVisMonikerFromGString(MemHandle block, ChunkHandle chunk,
					GStateHandle gstring, word height,
					word width);
#endif
