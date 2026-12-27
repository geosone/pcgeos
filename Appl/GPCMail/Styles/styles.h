/*
 * styles.h -- the style stack and the tag handlers shared by
 * stylesStack.goc and stylesStyles.goc (Port32: the C of the asm of the
 * 16-bit build, asmcode/stylesStack.asm and stylesStyles.asm).
 */
#ifndef _MAIL_STYLES_GOH
#define _MAIL_STYLES_GOH

typedef ByteEnum StyleStackTag;
#define SST_START_HREF		0	/* offset (4) + token (2) */
#define SST_START_BLOCKQUOTE	1	/* offset (4) */
#define SST_START_ALIGN		2	/* offset (4) + align (2) */
#define SST_START_FORMATTED	3	/* old font ID (2) */

/* push data (0-6 bytes) with a tag on the style stack (the top is the
 * start of the chunk) */
extern void StyleStackPush(StyleStackTag tag, byte size, const byte *data);
/* the data of the first (top most) element with the tag, which is
 * removed; FALSE if there is none */
extern Boolean StyleStackPop(StyleStackTag tag, byte *data);

#endif
