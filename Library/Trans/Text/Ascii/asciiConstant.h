/*
 * asciiConstant.h -- after asciiConstant.def: the constants global to
 * the Ascii translation library.  The IDSF_xxx constants are used in
 * the Import/Export functions.
 */
#ifndef __ASCIICONSTANT_H
#define __ASCIICONSTANT_H

#define READ_WRITE_BLOCK_SIZE	4000

/*
 * Because the format enumeration (TransFormat) is defined with the
 * formats (Lib/libFormat.goc), there is a separate one for use in the
 * Export and Import directories.  It must match the formats of
 * libFormat.goc.  (No DBCS: no IDSF_JIS.)
 */
typedef word ImpexDataSpecificFormat;
#define IDSF_ASCII	0
#define IDSF__last	1	/* boundary checking */

#endif /* __ASCIICONSTANT_H */
