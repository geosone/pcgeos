/*
 * VP8 edge filters in C, the twin of webpfilter.asm (Port32/ABI.md): the
 * loop filters of RFC 6386 section 15 for one edge of 16 (or 8) samples,
 * the same arithmetic as the C reference in webpcore.inc (the host test
 * build) and as webpfilter.asm.  The 16-bit build keeps the asm.
 *
 * pixelsP points at q0 of the first sample; acrossStep crosses the edge
 * (from p0 to q0), alongStep goes from one sample of the edge to the next.
 * thresh is the edge limit (the filters compare against 2 * thresh + 1).
 *
 * See LICENSE.md and PATENTS.md for the SimpleWebP attribution.
 */

#include "webpint.h"

static int WebPAbs(int v)
{
    return v < 0 ? -v : v;
}

/* clip to -128..127 */
static int WebPClipSigned(int v)
{
    return v < -128 ? -128 : (v > 127 ? 127 : v);
}

/* clip to -16..15 */
static int WebPClipDelta(int v)
{
    return v < -16 ? -16 : (v > 15 ? 15 : v);
}

static byte WebPClipPixel(int v)
{
    return v < 0 ? 0 : (v > 255 ? 255 : (byte) v);
}

/*
 * The sample at p[n * step]; the edge is between p[-step] and p[0].
 * kind: 0 simple, 4 normal with the four-pixel update, 6 normal with the
 * six-pixel update.
 */
static void
WebPFilterEdge(byte *pixelsP, word acrossStep, word alongStep, word count,
               word thresh, word innerThresh, word hevThresh, word kind)
{
    int limit = 2 * (int) thresh + 1;
    int step = acrossStep;
    int p2, p1, p0, q0, q1, q2, a, a1, a2, a3;
    byte *p;
    Boolean hev;

    for (p = pixelsP; count != 0; count--, p += alongStep) {
        p1 = p[-2 * step];
        p0 = p[-step];
        q0 = p[0];
        q1 = p[step];
        if (4 * WebPAbs(p0 - q0) + WebPAbs(p1 - q1) > limit) {
            continue;
        }
        if (kind == 0) {
            hev = TRUE;		/* the simple filter has the two-pixel update */
        } else {
            int p3 = p[-4 * step];

            p2 = p[-3 * step];
            q2 = p[2 * step];
            if (WebPAbs(p3 - p2) > (int) innerThresh ||
                WebPAbs(p2 - p1) > (int) innerThresh ||
                WebPAbs(p1 - p0) > (int) innerThresh ||
                WebPAbs(q1 - q0) > (int) innerThresh ||
                WebPAbs(q2 - q1) > (int) innerThresh ||
                WebPAbs(p[3 * step] - q2) > (int) innerThresh) {
                continue;
            }
            hev = WebPAbs(p1 - p0) > (int) hevThresh ||
                  WebPAbs(q1 - q0) > (int) hevThresh;
        }
        if (hev) {
            /* two pixels: p0 and q0 */
            a = 3 * (q0 - p0) + WebPClipSigned(p1 - q1);
            a1 = WebPClipDelta((a + 4) >> 3);
            a2 = WebPClipDelta((a + 3) >> 3);
            p[-step] = WebPClipPixel(p0 + a2);
            p[0] = WebPClipPixel(q0 - a1);
        } else if (kind == 4) {
            /* four pixels: no p1 - q1 term, outer correction (a1 + 1) >> 1 */
            a = 3 * (q0 - p0);
            a1 = WebPClipDelta((a + 4) >> 3);
            a2 = WebPClipDelta((a + 3) >> 3);
            a3 = (a1 + 1) >> 1;
            p[-2 * step] = WebPClipPixel(p1 + a3);
            p[-step] = WebPClipPixel(p0 + a2);
            p[0] = WebPClipPixel(q0 - a1);
            p[step] = WebPClipPixel(q1 - a3);
        } else {
            /* six pixels */
            a = WebPClipSigned(3 * (q0 - p0) + WebPClipSigned(p1 - q1));
            a1 = (27 * a + 63) >> 7;
            a2 = (18 * a + 63) >> 7;
            a3 = (9 * a + 63) >> 7;
            p[-3 * step] = WebPClipPixel(p2 + a3);
            p[-2 * step] = WebPClipPixel(p1 + a2);
            p[-step] = WebPClipPixel(p0 + a1);
            p[0] = WebPClipPixel(q0 - a1);
            p[step] = WebPClipPixel(q1 - a2);
            p[2 * step] = WebPClipPixel(q2 - a3);
        }
    }
}

void _pascal
WebPFilterSimple(byte *pixelsP, word acrossStep, word alongStep, word count,
                 word thresh)
{
    WebPFilterEdge(pixelsP, acrossStep, alongStep, count, thresh, 0, 0, 0);
}

void _pascal
WebPFilter24(byte *pixelsP, word acrossStep, word alongStep, word count,
             word thresh, word innerThresh, word hevThresh)
{
    WebPFilterEdge(pixelsP, acrossStep, alongStep, count, thresh,
                   innerThresh, hevThresh, 4);
}

void _pascal
WebPFilter26(byte *pixelsP, word acrossStep, word alongStep, word count,
             word thresh, word innerThresh, word hevThresh)
{
    WebPFilterEdge(pixelsP, acrossStep, alongStep, count, thresh,
                   innerThresh, hevThresh, 6);
}
