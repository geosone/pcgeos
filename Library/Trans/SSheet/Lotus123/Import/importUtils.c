/*
 * importUtils.c -- after importUtils.asm: what the import of a Lotus file
 * shares: the table of the characters of the Lotus (LICS) character set
 * above 0x7f in the GEOS character set (ImportTable), the translation of
 * a text with it (ImportTranslateText), the cell into the transfer item
 * (ImportSaveCell), and the reading of the file by byte, word and record
 * (ImportInputGetWord, ImportInputBufferLotusRecord,
 * ImportInputClearLotusRecord).  The formats of the asm that were
 * commented out (ImportTranslateFormat and ExportTranslateFormat, `if 0')
 * are not here either.
 */
#include <geos.h>
#include <char.h>
#include <stdlib.h>
#include <string.h>
#include "lotus123Constant.h"

/* the LICS characters 0x80 to 0xff as GEOS characters */
const byte ImportTable[128] = {
    C_GRAVE,           /*0x80 uppercase grave */
    C_ACUTE,           /*0x81 uppercase acute */
    C_CIRCUMFLEX,      /*0x82 uppercase circumflex */
    C_DIERESIS,        /*0x83 uppercase dieresis */
    C_TILDE,           /*0x84 uppercase tilde */
    C_PERIOD,          /*0x85 */
    C_PERIOD,          /*0x86 */
    C_PERIOD,          /*0x87 */
    C_PERIOD,          /*0x88 */
    C_PERIOD,          /*0x89 */
    C_PERIOD,          /*0x8a */
    C_PERIOD,          /*0x8b */
    C_PERIOD,          /*0x8c */
    C_PERIOD,          /*0x8d */
    C_PERIOD,          /*0x8e */
    C_PERIOD,          /*0x8f */
    C_GRAVE,           /*0x90 lowercase grave */
    C_ACUTE,           /*0x91 lowercase acute */
    C_CIRCUMFLEX,      /*0x92 lowercase circumflex */
    C_DIERESIS,        /*0x93 lowercase dieresis */
    C_TILDE,           /*0x94 lowercase tilde */
    C_LI_DOTLESS,      /*0x95 */
    C_EMDASH,          /*0x96 */
    C_PERIOD,          /*0x97 solid up arrow */
    C_PERIOD,          /*0x98 solid down arrow */
    C_PERIOD,          /*0x99 */
    C_BULLET,          /*0x9a solid bullet */
    C_PERIOD,          /*0x9b left arrow */
    C_PERIOD,          /*0x9c */
    C_PERIOD,          /*0x9d */
    C_PERIOD,          /*0x9e */
    C_PERIOD,          /*0x9f */
    C_FLORIN,          /*0xa0 */
    C_EXCLAMDOWN,      /*0xa1 */
    C_CENT,            /*0xa2 */
    C_STERLING,        /*0xa3 */
    C_QUOTEDBLLEFT,    /*0xa4 */
    C_YEN,             /*0xa5 */
    C_CAP_D,           /*0xa6 peseta */
    C_SECTION,         /*0xa7 */
    C_CURRENCY,        /*0xa8 */
    C_COPYRIGHT,       /*0xa9 */
    C_ORDFEMININE,     /*0xaa */
    C_GUILLEDBLLEFT,   /*0xab */
    C_U_DELTA,         /*0xac */
    C_L_PI,            /*0xad */
    C_GREATEREQUAL,    /*0xae */
    C_DIVISION,        /*0xaf */
    C_DEGREE,          /*0xb0 */
    C_PLUSMINUS,       /*0xb1 */
    C_TWO,             /*0xb2 superior numeral two */
    C_THREE,           /*0xb3 superior numeral three */
    C_QUOTEDBLRIGHT,   /*0xb4 */
    C_L_MU,            /*0xb5 */
    C_PARAGRAPH,       /*0xb6 */
    C_CNTR_DOT,        /*0xb7 */
    C_TRADEMARK,       /*0xb8 */
    C_ONE,             /*0xb9 superior numeral one */
    C_ORDMASCULINE,    /*0xba */
    C_GUILLEDBLRIGHT,  /*0xbb */
    C_PERIOD,          /*0xbc 1/4 */
    C_PERIOD,          /*0xbd 1/2 */
    C_LESSEQUAL,       /*0xbe */
    C_QUESTIONDOWN,    /*0xbf */
    C_UA_GRAVE,        /*0xc0 */
    C_UA_ACUTE,        /*0xc1 */
    C_UA_CIRCUMFLEX,   /*0xc2 */
    C_UA_TILDE,        /*0xc3 */
    C_UA_DIERESIS,     /*0xc4 */
    C_UA_RING,         /*0xc5 */
    C_U_AE,            /*0xc6 */
    C_UC_CEDILLA,      /*0xc7 */
    C_UE_GRAVE,        /*0xc8 */
    C_UE_ACUTE,        /*0xc9 */
    C_UE_CIRCUMFLEX,   /*0xca */
    C_UE_DIERESIS,     /*0xcb */
    C_UI_GRAVE,        /*0xcc */
    C_UI_ACUTE,        /*0xcd */
    C_UI_CIRCUMFLEX,   /*0xce */
    C_UI_DIERESIS,     /*0xcf */
    C_CAP_D,           /*0xd0 uppercase D-strong, Eth */
    C_UN_TILDE,        /*0xd1 */
    C_UO_GRAVE,        /*0xd2 */
    C_UO_ACUTE,        /*0xd3 */
    C_UO_CIRCUMFLEX,   /*0xd4 */
    C_UO_TILDE,        /*0xd5 */
    C_UO_DIERESIS,     /*0xd6 */
    C_U_OE,            /*0xd7 */
    C_UO_SLASH,        /*0xd8 */
    C_UU_GRAVE,        /*0xd9 */
    C_UU_ACUTE,        /*0xda */
    C_UU_CIRCUMFLEX,   /*0xdb */
    C_UU_DIERESIS,     /*0xdc */
    C_UY_DIERESIS,     /*0xdd  */
    C_CAP_P,           /*0xde uppercase Thorn */
    C_GERMANDBLS,      /*0xdf */
    C_LA_GRAVE,        /*0xe0 */
    C_LA_ACUTE,        /*0xe1 */
    C_LA_CIRCUMFLEX,   /*0xe2 */
    C_LA_TILDE,        /*0xe3 */
    C_LA_DIERESIS,     /*0xe4 */
    C_LA_RING,         /*0xe5 */
    C_L_AE,            /*0xe6 */
    C_LC_CEDILLA,      /*0xe7 */
    C_LE_GRAVE,        /*0xe8 */
    C_LE_ACUTE,        /*0xe9 */
    C_LE_CIRCUMFLEX,   /*0xea */
    C_LE_DIERESIS,     /*0xeb */
    C_LI_GRAVE,        /*0xec */
    C_LI_ACUTE,        /*0xed */
    C_LI_CIRCUMFLEX,   /*0xee */
    C_LI_DIERESIS,     /*0xef */
    C_SMALL_D,         /*0xf0 lowercase d-stroke, eth */
    C_LN_TILDE,        /*0xf1 */
    C_LO_GRAVE,        /*0xf2 */
    C_LO_ACUTE,        /*0xf3 */
    C_LO_CIRCUMFLEX,   /*0xf4 */
    C_LO_TILDE,        /*0xf5 */
    C_LO_DIERESIS,     /*0xf6 */
    C_L_OE,            /*0xf7 */
    C_LO_SLASH,        /*0xf8 */
    C_LU_GRAVE,        /*0xf9 */
    C_LU_ACUTE,        /*0xfa */
    C_LU_CIRCUMFLEX,   /*0xfb */
    C_LU_DIERESIS,     /*0xfc */
    C_LY_DIERESIS,     /*0xfd */
    C_SMALL_P,         /*0xfe lowercase Thorn */
    C_PERIOD,          /*0xff */
};

/***********************************************************************
 *		ImportTranslateText
 ***********************************************************************
 * SYNOPSIS:	Translate from LICS to the GEOS character set
 * PASS:	src, srcLen the source text, its length including the
 *		null; maxChars the number of characters at most to
 *		store in dest (the length of dest is that and the null)
 * RETURN:	dest has the characters and a null
 ***********************************************************************/
void
ImportTranslateText(const byte *src, word srcLen, word maxChars, byte *dest)
{
    word cx = srcLen;

    if (cx > maxChars)
	cx = maxChars;
    if (cx)
	cx--;				/* subtract the null */
    while (cx--) {
	byte b = *src++;

	*dest++ = (b & 0x80) ? ImportTable[b & 0x7f] : b;
    }
    *dest = 0;
}

/***********************************************************************
 *		ImportSaveCell
 ***********************************************************************
 * SYNOPSIS:	Save the cell contents in the cell data array of the
 *		transfer item (row and column of the cell are in
 *		f->ss), and extend the scrap to the cell
 ***********************************************************************/
void
ImportSaveCell(LotusImport *f, word size, const byte *cell)
{
    f->ss.SSMDAS_dataArraySpecifier = DAS_CELL;
    SSMetaDataArrayAddEntry(&f->ss, SSMAEF_ADD_IN_ROW_ORDER, size, cell);
    if ((sword) f->ss.SSMDAS_row > (sword) f->endRow)
	f->endRow = f->ss.SSMDAS_row;
    if ((sword) f->ss.SSMDAS_col > (sword) f->endCol)
	f->endCol = f->ss.SSMDAS_col;
}

/***********************************************************************
 *		ImportInputGetByte, ImportInputGetWord
 ***********************************************************************
 * RETURN:	TE_NO_ERROR; TE_FILE_READ at the end of the file or at an
 *		error
 ***********************************************************************/
static TransError
ImportInputGetByte(LotusImport *f, byte *b)
{
    word ch;

    if (InputCacheGetChar(f->cache, &ch))
	return TE_FILE_READ;
    *b = (byte) ch;
    return TE_NO_ERROR;
}

TransError
ImportInputGetWord(LotusImport *f, word *w)
{
    byte lo, hi;
    TransError err;

    if ((err = ImportInputGetByte(f, &lo)) != TE_NO_ERROR ||
	(err = ImportInputGetByte(f, &hi)) != TE_NO_ERROR)
	return err;
    *w = (word) (lo | (hi << 8));
    return TE_NO_ERROR;
}

/***********************************************************************
 *		ImportInputBufferLotusRecord
 ***********************************************************************
 * SYNOPSIS:	Read the data of a record (size bytes) into a buffer
 * RETURN:	TE_NO_ERROR (f->rec is the data, NULL for a record of no
 *		bytes), TE_OUT_OF_MEMORY, or TE_FILE_READ
 ***********************************************************************/
TransError
ImportInputBufferLotusRecord(LotusImport *f, word size)
{
    word i;

    f->rec = NULL;
    f->recSize = size;
    if (!size)
	return TE_NO_ERROR;
    f->rec = malloc(size);
    if (!f->rec)
	return TE_OUT_OF_MEMORY;
    for (i = 0; i < size; i++) {
	TransError err = ImportInputGetByte(f, &f->rec[i]);

	if (err != TE_NO_ERROR)
	    return err;
    }
    return TE_NO_ERROR;
}

/***********************************************************************
 *		ImportInputClearLotusRecord
 ***********************************************************************
 * SYNOPSIS:	Free the buffer of the record
 ***********************************************************************/
void
ImportInputClearLotusRecord(LotusImport *f)
{
    if (f->rec)
	free(f->rec);
    f->rec = NULL;
    f->recSize = 0;
}
