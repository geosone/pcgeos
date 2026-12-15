/*
 * fontdrvrManager.c -- fontdrvrManager.asm in C: Font_Gen_Path (FONT_GEN_PATH), the
 * font driver's DR_FONT_GEN_PATH for the font of a GState.  (The 16-bit
 * build links it in the application, drawfont.goc calls it.)
 */
#include <geos.h>
#include <geosdriver.h>
#include <graphics.h>
#include <Internal/fontDr.h>
#include <string.h>

void _pascal Font_Gen_Path(GStateHandle gs, word ch, word flags)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_cx = flags;			/* FontGenPathFlags */
    r.DR_dx = ch;			/* the character to generate */
    r.DR_bx = gs;			/* the GState */
    r.DR_di = gs;
    (void) GrCallFontDriver(gs, DR_FONT_GEN_PATH, &r);
}
