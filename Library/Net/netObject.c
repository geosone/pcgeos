/*
 * netObject.c -- after netObject.asm: properties of network objects
 * (NetWare bindery).
 */
#include "netInt.h"
#include <Ansi/string.h>

/* NetObjectReadPropertyValue: TRUE: an error */
Boolean _pascal NetObjectReadPropertyValue(
    NetObjectReadPropertyValueStruct *params)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = NOF_READ_PROPERTY_VALUE;
    r.DR_bpPtr = params;
    return NetCallDriver(DR_NET_OBJECT_FUNCTION, &r);
}

/* NetObjectEnumProperties: the property names in the chunk array of mh */
ChunkHandle _pascal NetObjectEnumProperties(NetEnumBufferType bt, MemHandle mh)
{
    DriverRegs r;
    ChunkHandle chunk;

    memset(&r, 0, sizeof(r));
    (void) NetEnum(DR_NET_OBJECT_FUNCTION, NOF_ENUM_PROPERTIES, &r, bt, mh,
		   &chunk);
    return chunk;
}
