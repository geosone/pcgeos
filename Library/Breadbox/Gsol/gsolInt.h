/* gsolInt.h -- what gsol.goc and gsparse.c share (Port32) */
#ifndef __GSOLINT_H
#define __GSOLINT_H

extern Boolean _pascal GSOLOneGStringElement(byte *elm, GStateHandle gstate,
					     MemHandle h_global);
extern void _pascal My_GrParseGString(GStateHandle gstate,
				      GStateHandle gstring, word flags,
				      MemHandle h);

#endif
