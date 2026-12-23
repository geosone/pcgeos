/*
 * exportUtils.c -- after exportExport.asm (the table, ExportTranslateText)
 * and export.asm (ExportWriteRecord): what the export of a Lotus file
 * shares: the table of the characters of the GEOS character set above
 * 0x7f in the Lotus (LICS) character set (ExportTable), the translation
 * of a text with it, and the writing of a record.  The asm's
 * ExportTranslateName (translation of the names to ranges) and
 * ExportTranslateFormat are `if 0': not here either.
 */
#include <geos.h>
#include <char.h>
#include <string.h>
#include "lotus123Constant.h"

/* the GEOS characters 0x80 to 0xff as LICS characters */
const byte ExportTable[128] = {
    0xc4,              /*C_UA_DIERESIS */
    0xc5,              /*C_UA_RING	 */
    0xc7,              /*C_UC_CEDILLA	 */
    0xc9,              /*C_UE_ACUTE	 */
    0xd1,              /*C_UN_TILDE	 */
    0xd6,              /*C_UO_DIERESIS	 */
    0xdc,              /*C_UU_DIERESIS	 */
    0xe1,              /*C_LA_ACUTE	 */
    0xe0,              /*C_LA_GRAVE	 */
    0xe2,              /*C_LA_CIRCUMFLEX	 */
    0xe4,              /*C_LA_DIERESIS	 */
    0xe3,              /*C_LA_TILDE	 */
    0xe5,              /*C_LA_RING	 */
    0xe7,              /*C_LC_CEDILLA	 */
    0xe9,              /*C_LE_ACUTE	 */
    0xe8,              /*C_LE_GRAVE */
    0xea,              /*C_LE_CIRCUMFLEX	 */
    0xeb,              /*C_LE_DIERESIS	 */
    0xed,              /*C_LI_ACUTE	 */
    0xec,              /*C_LI_GRAVE	 */
    0xee,              /*C_LI_CIRCUMFLEX	 */
    0xef,              /*C_LI_DIERESIS	 */
    0xf1,              /*C_LN_TILDE	 */
    0xf3,              /*C_LO_ACUTE	 */
    0xf2,              /*C_LO_GRAVE	 */
    0xf4,              /*C_LO_CIRCUMFLEX	 */
    0xf6,              /*C_LO_DIERESIS	 */
    0xf5,              /*C_LO_TILDE	 */
    0xfa,              /*C_LU_ACUTE	 */
    0xf9,              /*C_LU_GRAVE	 */
    0xfb,              /*C_LU_CIRCUMFLEX	 */
    0xfc,              /*C_LU_DIERESIS	 */
    C_PERIOD,          /*C_DAGGER	 */
    0xb0,              /*C_DEGREE */
    0xa2,              /*C_CENT		 */
    0xa3,              /*C_STERLING	 */
    0xa7,              /*C_SECTION	 */
    0x9a,              /*C_BULLET	 */
    0xb6,              /*C_PARAGRAPH	 */
    0xdf,              /*C_GERMANDBLS	 */
    C_PERIOD,          /*C_REGISTERED	 */
    0xa9,              /*C_COPYRIGHT	 */
    0xb8,              /*C_TRADEMARK	 */
    0x91,              /*C_ACUTE		 */
    0x93,              /*C_DIERESIS	 */
    C_PERIOD,          /*C_NOTEQUAL	 */
    0xc6,              /*C_U_AE		 */
    0xd8,              /*C_UO_SLASH	 */
    C_PERIOD,          /*C_INFINITY	 */
    0xb1,              /*C_PLUSMINUS	 */
    0xbe,              /*C_LESSEQUAL	 */
    0xae,              /*C_GREATEREQUAL	 */
    0xa5,              /*C_YEN		 */
    0xb5,              /*C_L_MU		 */
    C_PERIOD,          /*C_L_DELTA	 */
    C_PERIOD,          /*C_U_SIGMA	 */
    C_L_PI,            /*C_U_PI	 */
    0xad,              /*C_L_PI		 */
    C_PERIOD,          /*C_INTEGRAL	 */
    0xaa,              /*C_ORDFEMININE	 */
    0xba,              /*C_ORDMASCULINE	 */
    C_PERIOD,          /*C_U_OMEGA	 */
    0xe6,              /*C_L_AE		 */
    0xf8,              /*C_LO_SLASH	 */
    0xbf,              /*C_QUESTIONDOWN	 */
    0xa1,              /*C_EXCLAMDOWN	 */
    C_PERIOD,          /*C_LOGICAL_NOT	 */
    C_PERIOD,          /*C_ROOT		 */
    0xa0,              /*C_FLORIN	 */
    C_PERIOD,          /*C_APPROX_EQUAL	 */
    0xac,              /*C_U_DELTA	 */
    0xab,              /*C_GUILLEDBLLEFT	 */
    0xbb,              /*C_GUILLEDBLRIGHT */
    C_PERIOD,          /*C_ELLIPSIS	 */
    C_PERIOD,          /*C_NONBRKSPACE	 */
    0xc0,              /*C_UA_GRAVE	 */
    0xc3,              /*C_UA_TILDE	 */
    0xd5,              /*C_UO_TILDE	 */
    0xd7,              /*C_U_OE		 */
    0xf7,              /*C_L_OE		 */
    0x96,              /*C_ENDASH */
    0x96,              /*C_EMDASH	 */
    0xa4,              /*C_QUOTEDBLLEFT	 */
    0xb4,              /*C_QUOTEDBLRIGHT	 */
    C_PERIOD,          /*C_QUOTESNGLEFT	 */
    C_PERIOD,          /*C_QUOTESNGRIGHT	 */
    0xaf,              /*C_DIVISION	 */
    0x9a,              /*C_DIAMONDBULLET */
    0xfd,              /*C_LY_DIERESIS */
    0xdd,              /*C_UY_DIERESIS	 */
    C_SLASH,           /*C_FRACTION */
    0xa8,              /*C_CURRENCY	 */
    C_LESS_THAN,       /*C_GUILSNGLEFT	 */
    C_GREATER_THAN,    /*C_GUILSNGRIGHT	 */
    C_SMALL_Y,         /*C_LY_ACUTE */
    C_CAP_Y,           /*C_UY_ACUTE */
    C_PERIOD,          /*C_DBLDAGGER	 */
    0xb7,              /*C_CNTR_DOT	 */
    C_PERIOD,          /*C_SNGQUOTELOW	 */
    C_PERIOD,          /*C_DBLQUOTELOW	 */
    C_PERIOD,          /*C_PERTHOUSAND	 */
    0xc2,              /*C_UA_CIRCUMFLEX	 */
    0xca,              /*C_UE_CIRCUMFLEX	 */
    0xc1,              /*C_UA_ACUTE	 */
    0xcb,              /*C_UE_DIERESIS	 */
    0xc8,              /*C_UE_GRAVE	 */
    0xcd,              /*C_UI_ACUTE	 */
    0xce,              /*C_UI_CIRCUMFLEX	 */
    0xcf,              /*C_UI_DIERESIS	 */
    0xcc,              /*C_UI_GRAVE	 */
    0xd3,              /*C_UO_ACUTE	 */
    0xd4,              /*C_UO_CIRCUMFLEX	 */
    C_PERIOD,          /*C_LOGO		 */
    0xd2,              /*C_UO_GRAVE	 */
    0xda,              /*C_UU_ACUTE	 */
    0xdb,              /*C_UU_CIRCUMFLEX	 */
    0xd9,              /*C_UU_GRAVE	 */
    0x95,              /*C_LI_DOTLESS */
    0x92,              /*C_CIRCUMFLEX	 */
    0x94,              /*C_TILDE		 */
    C_PERIOD,          /*C_MACRON	 */
    C_PERIOD,          /*C_BREVE		 */
    C_PERIOD,          /*C_DOTACCENT	 */
    C_PERIOD,          /*C_RING		 */
    C_PERIOD,          /*C_CEDILLA	 */
    C_PERIOD,          /*C_HUNGARUMLAT	 */
    C_PERIOD,          /*C_OGONEK	 */
    C_PERIOD,          /*C_CARON		 */
};

/***********************************************************************
 *		ExportTranslateText
 ***********************************************************************
 * SYNOPSIS:	Translate from the GEOS character set to LICS: at most
 *		count characters, up to and including the null; when
 *		the count is reached the last one is made the null
 * RETURN:	the number of characters stored, with the null
 ***********************************************************************/
word
ExportTranslateText(const byte *src, word count, byte *dest)
{
    word n = 0;
    byte b;

    do {
	b = *src++;
	if (b & 0x80)
	    b = ExportTable[b & 0x7f];
	*dest++ = b;
	n++;
    } while (b && --count);
    if (b)
	dest[-1] = 0;
    return n;
}

/***********************************************************************
 *		ExportWriteRecord
 ***********************************************************************
 * SYNOPSIS:	Write the record: the opcode, the length and the length
 *		bytes of ESF_DATA.  (The asm did not look at the result
 *		of the write; a failed write is TE_FILE_WRITE here.)
 ***********************************************************************/
void
ExportWriteRecord(LotusExport *f, word token, word length)
{
    word size = (word) (4 + length);

    f->rec[0] = (byte) token;
    f->rec[1] = (byte) (token >> 8);
    f->rec[2] = (byte) length;
    f->rec[3] = (byte) (length >> 8);
    if (FileWrite(f->file, f->rec, size, FALSE) != size)
	f->writeError = TRUE;
}
