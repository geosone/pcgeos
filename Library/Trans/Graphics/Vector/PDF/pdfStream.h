/*
 * pdfStream.h -- the native helpers of pdf.lib: the spooler stream and
 * what the kernel keeps in the GState and the font driver.  DOS16 has
 * them in pdfStream.asm; Port32 in pdfStream.c.
 */
#ifndef PDF_STREAM_H
#define PDF_STREAM_H
#include "pdfWriter.h"
#include "pdfFont.h"

/* zero if all bytes went to the stream */
word _pascal PDFSTREAMWRITE(PdfToken token, PdfStrategy strategy,
                            const void *data, word size);
/* the native 16.8 text width, << 8 */
dword _pascal PDFTEXTWIDTHFIXED(GStateHandle gs, const char *textP, word count);
/* count, skip, then the byte factors of the dash pairs (12 bytes) */
void _pascal PDFGETDASH(GStateHandle gs, byte *dashP);
/* the baseline displacement of super- or subscript text, an integer */
sdword _pascal PDFSCRIPTY(GStateHandle gs);
/* attach a saved null-window GState to a bitmap's window (0, or
 * PDF_STATE_ERROR) */
word _pascal PDFATTACHWINDOW(GStateHandle gs, WindowHandle window);
/* nonzero for an outline font */
word _pascal PDFFONTISOUTLINE(GStateHandle gs);
/* append a glyph's outline to a recording GState (0, or PDF_UNSUPPORTED) */
word _pascal PDFGENCHAR(GStateHandle gs, word character);
/* the selected TrueType face; nonzero if the maker is TrueType */
word _pascal PDFGETTTFFACE(GStateHandle gs, PdfFontFace *faceP);
#endif
