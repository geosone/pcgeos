/*
 * pdf.h -- the native PDF backend (pdf.lib), the C side of
 * Include/pdf.def: a job with the spooler's stream, then per page
 * PDFSTARTPAGE, PDFSETTRANSFORM, PDFGSTRING and PDFENDPAGE;
 * PDFDESTROY finishes the file and always frees the job.  The word
 * results are zero on success (PDFGSTRING: the GSRetType).
 */
#ifndef __PDF_H
#define __PDF_H

#include <geos.h>
#include <graphics.h>
#ifdef GEOS_PORT32
#include <geosdriver.h>

MemHandle PDFCREATE(dword token, DriverStrategy *strategy, word width,
		    word height);
word PDFSTARTPAGE(MemHandle h);
word PDFSETTRANSFORM(MemHandle h, const TransMatrix *t);
word PDFGSTRING(MemHandle h, GStateHandle string, word flags);
word PDFENDPAGE(MemHandle h);
word PDFDESTROY(MemHandle h);
#endif

#endif
