/*
 * thwr.c -- a handwriting recognition library for the library.ui.boot.hwr
 * test (Port32/Tests), with the entries of hwr.h (HWRRoutine order in
 * thwr.gp).  It knows one gesture and one way of writing:
 *   - a single stroke from right to left, nearly level, is GT_BACKSPACE;
 *   - otherwise each stroke is a character: 'a' for the first of the
 *     ink, 'b' for the second and so on, offered to the character filter
 *     as the only choice.
 */
#include <geos.h>
#include <heap.h>
#include <geode.h>
#include <hwr.h>
#include <char.h>

#define MAX_POINTS	1000

static InkPoint points[MAX_POINTS];
static word numPoints;
static Boolean busy;
static HWRCharFilter *charFilter;
static void *charFilterData;

Boolean THWRBeginInteraction(void)
{
    if (busy)
	return TRUE;
    busy = TRUE;
    return FALSE;
}

void THWREndInteraction(void)
{
    busy = FALSE;
    numPoints = 0;
    charFilter = NULL;
}

void THWRReset(void)
{
    numPoints = 0;
    charFilter = NULL;
}

void THWRDisableCharRange(wchar firstChar, wchar lastChar)
{
    (void) firstChar;
    (void) lastChar;
}

void THWREnableCharRange(wchar firstChar, wchar lastChar)
{
    (void) firstChar;
    (void) lastChar;
}

void THWRSetCharFilterCallback(HWRCharFilter *callback, void *callbackData)
{
    charFilter = callback;
    charFilterData = callbackData;
}

void THWRSetStringFilterCallback(HWRStringFilter *callback,
				 void *callbackData)
{
    (void) callback;
    (void) callbackData;
}

void THWRAddPoint(InkXCoord xCoord, sword yCoord, dword timeStamp)
{
    (void) timeStamp;
    if (numPoints < MAX_POINTS) {
	points[numPoints].IP_x = xCoord;
	points[numPoints].IP_y = (word) yCoord;
	numPoints++;
    }
}

void THWRAddPoints(word n, InkPoint *p)
{
    word i;

    for (i = 0; i < n; i++)
	THWRAddPoint(p[i].IP_x, (sword) p[i].IP_y, 0);
}

static sword X(word i)
{
    return (sword) (points[i].IP_x & ~IXC_TERMINATE_STROKE);
}

/* the gesture's type; no data */
word THWRDoGestureRecognition(dword *data)
{
    word i, last = (word) (numPoints - 1);
    sword dy;

    *data = 0;
    if (numPoints < 2)
	return GT_NO_GESTURE;
    for (i = 0; i < last; i++)
	if (points[i].IP_x & IXC_TERMINATE_STROKE)
	    return GT_NO_GESTURE;	/* more than one stroke */
    dy = (sword) ((sword) points[last].IP_y - (sword) points[0].IP_y);
    if (X(0) - X(last) >= 30 && dy < 10 && dy > -10)
	return GT_BACKSPACE;
    return GT_NO_GESTURE;
}

wchar THWRDoSingleCharRecognition(void)
{
    return numPoints ? 'a' : 0;
}

/* a block of the characters, null terminated */
MemHandle THWRDoMultipleCharRecognition(void)
{
    char s[64];
    word i, n = 0;
    MemHandle mh;
    char *d;

    for (i = 0; i < numPoints; i++)
	if ((points[i].IP_x & IXC_TERMINATE_STROKE) || i == numPoints - 1) {
	    wchar c = (wchar) ('a' + n % 26);

	    if (charFilter)
		c = charFilter(1, 0, 0, &c, charFilterData);
	    if (c && n < sizeof(s) - 1)
		s[n++] = (char) c;
	}
    s[n++] = 0;
    mh = MemAlloc(n, HF_DYNAMIC | HF_SHARABLE, HAF_LOCK);
    if (!mh)
	return 0;
    d = MemDeref(mh);
    for (i = 0; i < n; i++)
	d[i] = s[i];
    MemUnlock(mh);
    return mh;
}

word THWRGetHWRManufID(void)
{
    return MANUFACTURER_ID_GEOWORKS;
}

void THWRSetContext(HWRContext *context)
{
    (void) context;
}

void THWRSetLanguage(word language)
{
    (void) language;
}

MemHandle THWRGetGestureBounds(void)
{
    return 0;
}

MemHandle THWRResetMacro(void)
{
    return 0;
}

MemHandle THWRGetCharBounds(void)
{
    return 0;
}
