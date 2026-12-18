/*
 * thwr.c -- a handwriting recognition library for the library.ui.boot.hwr
 * test (Port32/Tests), with the entries of hwr.h (HWRRoutine order in
 * thwr.gp).  It knows one gesture and one way of writing:
 *   - a single stroke from right to left, nearly level, is GT_BACKSPACE;
 *   - otherwise each stroke is a character: 'a' for the first of the
 *     ink, 'b' for the second and so on, offered to the character filter
 *     as the only choice.
 * For the Crossword test (app.cword.pen) it also knows the gestures of the
 * Graffiti kind, by their shape (a single stroke of at least 30 points):
 *   - straight up (not 10 points to the side): GT_CHAR '?';
 *   - straight down: GT_MODE_CHAR 'M' (a macro is in progress until it
 *     is ended: GT_REPLACE_LAST_CHAR or a reset);
 *   - diagonal, down and to the right (neither axis more than twice the
 *     other): GT_REPLACE_LAST_CHAR 'B';
 *   - diagonal, up and to the right: GT_IGNORE_GESTURE.
 * and has the bounds of the last character and of the last gesture
 * (HWRR_GET_CHAR_BOUNDS, HWRR_GET_GESTURE_BOUNDS) and the macro
 * (HWRR_RESET_MACRO) of the 2.1 API (thwr.rev has protocol 2.0).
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

/* the bounds of the last character offered to the filter and of the last
 * gesture (the points of its stroke), on the screen */
static Rectangle charBounds, gestureBounds;
/* a mode character was made by a gesture: the macro is in progress */
static Boolean macroInProgress;

static void BoundsOf(word from, word to, Rectangle *r)
{
    word i;

    r->R_left = r->R_right = X(from);
    r->R_top = r->R_bottom = (sword) points[from].IP_y;
    for (i = from + 1; i <= to; i++) {
	sword x = X(i), y = (sword) points[i].IP_y;

	if (x < r->R_left)
	    r->R_left = x;
	if (x > r->R_right)
	    r->R_right = x;
	if (y < r->R_top)
	    r->R_top = y;
	if (y > r->R_bottom)
	    r->R_bottom = y;
    }
}

/* the gesture's type; its data (a character) in *data */
word THWRDoGestureRecognition(dword *data)
{
    word i, last = (word) (numPoints - 1);
    sword dx, dy;

    *data = 0;
    if (numPoints < 2)
	return GT_NO_GESTURE;
    for (i = 0; i < last; i++)
	if (points[i].IP_x & IXC_TERMINATE_STROKE)
	    return GT_NO_GESTURE;	/* more than one stroke */
    BoundsOf(0, last, &gestureBounds);
    dx = (sword) (X(last) - X(0));
    dy = (sword) ((sword) points[last].IP_y - (sword) points[0].IP_y);
    if (-dx >= 30 && dy < 10 && dy > -10)
	return GT_BACKSPACE;
    if (dx < 10 && dx > -10 && dy <= -30) {
	macroInProgress = FALSE;
	*data = '?';
	return GT_CHAR;
    }
    if (dx < 10 && dx > -10 && dy >= 30) {
	macroInProgress = TRUE;
	*data = 'M';
	return GT_MODE_CHAR;
    }
    if (dx >= 30 && dy >= 30 && dx <= 2 * dy && dy <= 2 * dx) {
	macroInProgress = FALSE;
	*data = 'B';
	return GT_REPLACE_LAST_CHAR;
    }
    if (dx >= 30 && dy <= -30 && dx <= -2 * dy && -dy <= 2 * dx) {
	macroInProgress = FALSE;
	return GT_IGNORE_GESTURE;
    }
    return GT_NO_GESTURE;
}

wchar THWRDoSingleCharRecognition(void)
{
    return numPoints ? 'a' : 0;
}

/* a block of the characters, null terminated; each stroke is a letter in
 * the order of the strokes, and the filter is told its bounds first */
MemHandle THWRDoMultipleCharRecognition(void)
{
    char s[64];
    word i, n = 0, strokes = 0, start = 0;
    MemHandle mh;
    char *d;

    for (i = 0; i < numPoints; i++)
	if ((points[i].IP_x & IXC_TERMINATE_STROKE) || i == numPoints - 1) {
	    wchar c = (wchar) ('a' + strokes % 26);

	    BoundsOf(start, i, &charBounds);
	    start = i + 1;
	    strokes++;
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

/* a block with the rectangle */
static MemHandle RectBlock(const Rectangle *r)
{
    MemHandle mh = MemAlloc(sizeof(Rectangle), HF_DYNAMIC | HF_SHARABLE,
			    HAF_LOCK);

    if (!mh)
	return 0;
    *(Rectangle *) MemDeref(mh) = *r;
    MemUnlock(mh);
    return mh;
}

MemHandle THWRGetGestureBounds(void)
{
    return RectBlock(&gestureBounds);
}

/* the macro in progress ended: a block (the macro's) if there was one */
MemHandle THWRResetMacro(void)
{
    MemHandle mh = 0;

    if (macroInProgress)
	mh = MemAlloc(sizeof(word), HF_DYNAMIC | HF_SHARABLE, 0);
    macroInProgress = FALSE;
    return mh;
}

MemHandle THWRGetCharBounds(void)
{
    return RectBlock(&charBounds);
}
