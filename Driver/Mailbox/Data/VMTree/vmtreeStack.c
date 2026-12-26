/*
 * vmtreeStack.c -- after vmtreeStack.asm: the stack of the elements of a
 * transmission (a dword each), growing as needed.
 */
#include "vmtreeInt.h"

Boolean VMTSInit(VMTStack *s)
{
    s->VMTS_count = 0;
    s->VMTS_size = DEFAULT_STACK_BLOCK_SIZE / sizeof(dword);
    s->VMTS_elements = malloc(s->VMTS_size * sizeof(dword));
    return s->VMTS_elements != NULL;
}

Boolean VMTSPush(VMTStack *s, dword element)
{
    if (s->VMTS_count == s->VMTS_size) {
	word size = s->VMTS_size + DEFAULT_STACK_BLOCK_SIZE / sizeof(dword);
	dword *n = realloc(s->VMTS_elements, size * sizeof(dword));

	if (!n)
	    return FALSE;
	s->VMTS_elements = n;
	s->VMTS_size = size;
    }
    s->VMTS_elements[s->VMTS_count++] = element;
    return TRUE;
}

/* TRUE: there was one */
Boolean VMTSPop(VMTStack *s, dword *element)
{
    if (!s->VMTS_count)
	return FALSE;
    *element = s->VMTS_elements[--s->VMTS_count];
    return TRUE;
}

void VMTSFree(VMTStack *s)
{
    if (s->VMTS_elements)
	free(s->VMTS_elements);
    s->VMTS_elements = NULL;
    s->VMTS_count = s->VMTS_size = 0;
}
