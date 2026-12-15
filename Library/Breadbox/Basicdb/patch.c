/*
 * patch.c -- the C stubs of patch.asm (Basicdb): ElementArrayAddElement
 * with the size of a variable-sized element, and ElementArrayTokenToUsedIndex
 * with the callback data a dword.  The asm called the kernel's
 * register routines; the kernel's C ones are called here (Port32).
 */
#include <geos.h>
#include <chunkarr.h>
#include "patch.h"

word _pascal P_ElementArrayAddElement(optr arr, void *element, word size,
				      word callbackData,
				      PCB(Boolean, callback,
					  (void *elementToAdd,
					   void *elementFromArray,
					   dword valueForCallback)))
{
    return ElementArrayAddElementSized(arr, element, size, callbackData,
				       callback);
}

word _pascal P_ElementArrayTokenToUsedIndex(optr arr, word token,
					    dword callbackData,
					    PCB(Boolean, callback,
						(void *element,
						 dword cbData)))
{
    return ElementArrayTokenToUsedIndex(arr, token, callbackData, callback);
}
