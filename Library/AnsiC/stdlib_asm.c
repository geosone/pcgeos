/*
 * stdlib_asm.c -- after stdlib_asm.asm: qsort and bsearch (stdlib.h).
 *
 * qsort sorts with the kernel's ArrayQuickSort, as the asm, so elements
 * that compare equal end up in the same order.  The asm's callback
 * (_qsort_callback) found the caller's compare routine in qsort's stack
 * frame; ArrayQuickSort passes only a word, so Port32 keeps the routine
 * in a slot of a small table and passes the slot's number (a compare
 * routine may sort too, and threads sort at once).
 *
 * bsearch halves the array as the asm does, so of several equal
 * elements it finds the same one.
 *
 * Port32 (Port32/ABI.md): a compare routine returns an int of 32 bits;
 * its sign counts (the asm looked at the 16 bits of an int).  The asm's
 * EC check that the half of the array fits in 64K is gone: an array is
 * not a segment.
 */
#include <geos.h>
#include <chunkarr.h>
#include <timer.h>
#include <Ansi/stdlib.h>

typedef int QSortCompare(const void *, const void *);

#define QSORT_SLOTS	32

/* chunkarr.def's defaults (chunkarr.h has none) */
#define DEFAULT_INSERTION_SORT_LIMIT	6
#define DEFAULT_MEDIAN_LIMIT		0

static QSortCompare *volatile qsortSlots[QSORT_SLOTS];

/* _qsort_callback: the caller's routine on the two elements */
static word QSortCallback(void *el1, void *el2, word slot)
{
    int r = qsortSlots[slot](el1, el2);

    return (word) (r < 0 ? -1 : r > 0 ? 1 : 0);
}

void _pascal qsort(void *array, word count, word elementSize,
		   int (*compare)(const void *, const void *))
{
    QuickSortParameters params;
    word slot;

    if (count <= 1)
	return;
    /* a free slot for the compare routine */
    for (;;) {
	for (slot = 0; slot < QSORT_SLOTS; slot++) {
	    QSortCompare *expected = NULL;

	    if (__atomic_compare_exchange_n(&qsortSlots[slot], &expected,
					    compare, FALSE, __ATOMIC_ACQ_REL,
					    __ATOMIC_ACQUIRE))
		break;
	}
	if (slot < QSORT_SLOTS)
	    break;
	TimerSleep(1);			/* all in use: wait for one */
    }
    params.QSP_compareCallback = QSortCallback;
    params.QSP_lockCallback = NULL;
    params.QSP_unlockCallback = NULL;
    params.QSP_insertLimit = DEFAULT_INSERTION_SORT_LIMIT;
    params.QSP_medianLimit = DEFAULT_MEDIAN_LIMIT;
    ArrayQuickSort(array, count, elementSize, slot, &params);
    __atomic_store_n(&qsortSlots[slot], NULL, __ATOMIC_RELEASE);
}

void *_pascal bsearch(const void *key, const void *array, word count,
		      word elementSize,
		      int (*compare)(const void *, const void *))
{
    const byte *base = array;

    while (count) {
	/* the median element */
	word odd = count & 1;
	const byte *mid;
	int r;

	count >>= 1;
	mid = base + (dword) count * elementSize;
	r = compare(key, mid);
	if (r == 0)
	    return (void *) mid;
	if (r > 0) {
	    /* the high end: after the median, one less for an even count */
	    base = mid + elementSize;
	    if (!odd)
		count--;
	}
	/* else the low end: count / 2 elements from base */
    }
    return NULL;
}
