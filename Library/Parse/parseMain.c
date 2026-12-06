/*
 * parseMain.c -- after parseMain.asm: the library's entry, and the
 * separators of the numbers from the localization.
 */
#include "parseInt.h"
#include <library.h>

/* the decimal and list separators of the localization */
void _pascal ParserLocalizeFormats(void)
{
    LocalNumericFormat nf;

    LocalGetNumericFormat(&nf);
    decimalSep = (char) nf.decimalSeparator;
    listSep = (char) nf.listSeparator;
    argEndString[0] = (char) nf.listSeparator;
}

Boolean _pascal LibraryEntry(LibraryCallType ty, GeodeHandle client)
{
    (void) client;
    if (ty == LCT_ATTACH)
	ParserLocalizeFormats();
    return FALSE;
}
