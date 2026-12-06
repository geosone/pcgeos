/*
 * parseStack.c -- after parseStack.asm: rotating and dropping the top
 * arguments of the evaluation, their numbers on the float stack with
 * them.
 */
#include "parseInt.h"

/* the start of the argument below the top n */
static byte *ArgsEnd(EvalParameters *ep, word n, word *nFloats)
{
    byte *save = ep->EP_argStack, *end;

    *nFloats = 0;
    while (n--) {
	if (ASE_TYPE(ep->EP_argStack) & ESAT_NUMBER)
	    (*nFloats)++;
	Pop1Arg(ep);
    }
    end = ep->EP_argStack;
    ep->EP_argStack = save;
    return end;
}

/* the start of the argument below the one at arg */
static byte *NextArg(EvalParameters *ep, byte *arg)
{
    byte *save = ep->EP_argStack, *next;

    ep->EP_argStack = arg;
    Pop1Arg(ep);
    next = ep->EP_argStack;
    ep->EP_argStack = save;
    return next;
}

/* the nth argument (1 = the top) to the top, the others down one */
void StacksRotateUp(EvalParameters *ep, word n)
{
    byte buf[MAX_STRING_LENGTH_BUF_SIZE + EVAL_STRING_DATA_SIZE + 1];
    byte *top = ep->EP_argStack, *target;
    word nFloats, size, i;

    if (n == 1)
	return;
    target = top;
    for (i = 1; i < n; i++)
	target = NextArg(ep, target);
    (void) ArgsEnd(ep, n, &nFloats);
    if (ASE_TYPE(target) & ESAT_NUMBER)
	FloatRoll(nFloats);
    size = (word) (NextArg(ep, target) - target);
    memcpy(buf, target, size);
    memmove(top + size, top, (size_t) (target - top));
    memcpy(top, buf, size);
}

/* the top argument down to the nth, the others up one */
void StacksRotateDown(EvalParameters *ep, word n)
{
    byte buf[MAX_STRING_LENGTH_BUF_SIZE + EVAL_STRING_DATA_SIZE + 1];
    byte *top = ep->EP_argStack, *end;
    word nFloats, size;

    if (n == 1)
	return;
    end = ArgsEnd(ep, n, &nFloats);
    if (ASE_TYPE(top) & ESAT_NUMBER)
	FloatRollDown(nFloats);
    size = (word) (NextArg(ep, top) - top);
    memcpy(buf, top, size);
    memmove(top, top + size, (size_t) (end - top - size));
    memcpy(end - size, buf, size);
}

/* drop the top argument, and its number */
void StacksDropArg(EvalParameters *ep)
{
    if (ASE_TYPE(ep->EP_argStack) & ESAT_NUMBER)
	FloatDrop();
    Pop1Arg(ep);
}

void StacksDropNArgs(EvalParameters *ep, word n)
{
    while (n--)
	StacksDropArg(ep);
}
