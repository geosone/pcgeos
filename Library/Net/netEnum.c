/*
 * netEnum.c -- after netEnum.asm: the enumerations (users, connected
 * users, print queues, object properties).  The library makes the chunk
 * array in the caller's lmem block, calls the driver with a
 * NetEnumCallbackData, and the driver passes each element (a
 * null-terminated string) to NetEnumCallback.
 */
#include "netInt.h"
#include <Ansi/string.h>

/*
 * NetEnum: enumerate with the driver function `function' (and sub function
 * `subFunction' in al).  *chunk is the chunk array of the elements in
 * the block `mh'.  Only NEBT_CHUNK_ARRAY_VAR_SIZED is supported (the asm's
 * EC fatal error for the others).  TRUE: the carry flag of the driver
 * call (an error; ax in regs->DR_ax).
 */
Boolean NetEnum(word function, byte subFunction, DriverRegs *regs,
		NetEnumBufferType bufferType, MemHandle mh, ChunkHandle *chunk)
{
    NetEnumCallbackData necd;

    memset(&necd, 0, sizeof(necd));
    necd.NECD_handle = mh;
    necd.NECD_params.NEP_bufferType = bufferType;
    necd.NECD_netDriverFunction = (NetDriverFunction) function;
    necd.NECD_netDriverSubFunc = subFunction;
    EC_ERROR_IF(bufferType != NEBT_CHUNK_ARRAY_VAR_SIZED,
		NL_ERROR_ILLEGAL_BUFFER_TYPE);
    *chunk = ChunkArrayCreate(mh, 0, 0, 0);
    necd.NECD_buffer = ConstructOptr(mh, *chunk);
    regs->DR_ax = subFunction;
    regs->DR_dsSi = &necd;
    return NetCallDriver(function, regs);
}

#if ERROR_CHECK
static void ECCheckNetEnumCallbackData(NetEnumCallbackData *data)
{
    EC_ERROR_IF(data->NECD_params.NEP_bufferType > NEBT_CHUNK_ARRAY_VAR_SIZED,
		NL_ERROR_ILLEGAL_BUFFER_TYPE);
}
#endif

/*
 * NetEnumCallback: the driver passes the element data->NECD_curElement
 * (a null-terminated string); it goes to the end of the chunk array.
 * TRUE: no memory.
 */
Boolean _pascal NetEnumCallback(NetEnumCallbackData *data)
{
    word size;
    char *dest;

#if ERROR_CHECK
    ECCheckNetEnumCallbackData(data);
#endif
    switch (data->NECD_params.NEP_bufferType) {
    case NEBT_CHUNK_ARRAY_VAR_SIZED:
	size = (word) (strlen(data->NECD_curElement) + 1);
	dest = ChunkArrayAppend(data->NECD_buffer, size);
	if (!dest)
	    return TRUE;
	memcpy(dest, data->NECD_curElement, size);
	return FALSE;
    default:
	EC_ERROR(NL_ERROR);		/* NEBT_MEM, NEBT_CHUNK_ARRAY */
	return FALSE;
    }
}
