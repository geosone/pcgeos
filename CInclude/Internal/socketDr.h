/***********************************************************************
 *
 *	Copyright (c) Geoworks 1994 -- All Rights Reserved
 *
 *			GEOWORKS CONFIDENTIAL
 *
 * PROJECT:	  PCGEOS
 * MODULE:	  socketDr.h
 * FILE:	  socketDr.h
 *
 * AUTHOR:  	  Jennifer Wu: Jul 25, 1994
 *
 * REVISION HISTORY:
 *	Date	  Name	    Description
 *	----	  ----	    -----------
 *	7/25/94	  jwu	    Initial version
 *
 * DESCRIPTION:
 *	C definitions for SocketDr.def.
 *
 *
 * 	$Id: socketDr.h,v 1.1 97/04/04 15:53:49 newdeal Exp $
 *
 ***********************************************************************/
#ifndef _SOCKETDR_H_
#define _SOCKETDR_H_

#include "sockmisc.h"

/*---------------------------------------------------------------------------*
 * 
 * MbufHeader is identical to the PacketHeader structure defined in 
 * Internal/socketInt.def.
 *
 *---------------------------------------------------------------------------*/

#define IF_BCAST    0x01
#define	IF_MCAST    0x02

#pragma pack(push, 1)
typedef struct {
    word    	MH_dataSize;    	    	
    word    	MH_dataOffset;   	/* offset in bytes */
    byte    	MH_flags;
    word    	MH_domain;
    byte    	MH_reserved;
} MbufHeader;	    	    /* different name from ASM to satisfy glue */


typedef struct {
    MbufHeader 	DH_common;
    byte    	DH_addrSize;
    byte    	DH_addrOffset;	    	/* offset in bytes */
    word    	DH_lport;   	    	/* local port */
    word    	DH_rport;   	    	/* remote port */
} DatagramHeader;
#pragma pack(pop)

/* 
 * Get the ptr to the data in a data buffer.  Works for datagram buffers
 * also if cast to MbufHeader.
 */
#if ERROR_CHECK
#define mtod(x)   (ECCheckBounds(x), \
		   ECCheckBounds((byte *)(x) + ((x)->MH_dataOffset)), \
		   ((byte *)(x) + ((x)->MH_dataOffset)))
#else
#define mtod(x)   ((byte *)(x) + ((x)->MH_dataOffset))
#endif

/*
 * Get the ptr to the address in a datagram buffer.  
 * Analogous to mtod definition above.
 */
#if ERROR_CHECK
#define mtoa(x)	(ECCheckBounds(x), \
		 ECCheckBounds((byte *)(x) + ((x)->DH_addrOffset)), \
		 ((byte *)(x) + ((x)->DH_addrOffset)))
#else
#define mtoa(x)     ((byte *)(x) + ((x)->DH_addrOffset))
#endif


/*------------------------------------------------------------------------ *
 *
 *	SocketCloseType
 *
 *------------------------------------------------------------------------ */

typedef word SocketCloseType;	    	
#define SCT_FULL	0x0
#define SCT_HALF	0x1

/*------------------------------------------------------------------------ *
 *
 *	SocketSendMode	    
 *
 *------------------------------------------------------------------------ */
typedef word SocketSendMode;
#define SSM_NORMAL  	0x0
#define SSM_URGENT  	0x1

/*------------------------------------------------------------------------
 *
 *	SocketOptionType
 *
 *------------------------------------------------------------------------ */
typedef word SocketOptionType;
#define SOT_RECV_BUF	0x0
#define SOT_SEND_BUF	0x1
#define SOT_INLINE  	0x2
#define SOT_NODELAY 	0x3

/*------------------------------------------------------------------------
 *
 *	MediumOptionType
 *
 *------------------------------------------------------------------------ */
typedef word MediumOptionType;
#define MOT_ALWAYS_BUSY 0x0

/*------------------------------------------------------------------------ *
 *
 *	SocketDrError
 *
 *------------------------------------------------------------------------ */

typedef enum /*word*/ {
    SDE_NO_ERROR,   	    	   /* must be first */
    SDE_CONNECTION_REFUSED,        /* remote refuse to connect */
    SDE_CONNECTION_TIMEOUT, 	    /* remote does not respond  */
    SDE_MEDIUM_BUSY,                 /* active connection outside */
    SDE_INSUFFICIENT_MEMORY,        
    SDE_NOT_REGISTERED,               /* client has not reg with drvr */
    SDE_ALREADY_REGISTERED,           /* same client registering twice */
    SDE_CONNECTION_EXISTS,  	      /* opening duplicate connection */
    SDE_LINK_OPEN_FAILED,   	      /* couldn't open any links */
    SDE_DRIVER_NOT_FOUND,
    SDE_DESTINATION_UNREACHABLE,    	
    SDE_CONNECTION_RESET_BY_PEER,   
    SDE_CONNECTION_RESET,
    SDE_UNSUPPORTED_FUNCTION,
    SDE_INVALID_CONNECTION_HANDLE,
    SDE_INVALID_ADDR_FOR_LINK,
    SDE_INVALID_ADDR,
    SDE_TEMPORARY_ERROR,
    SDE_INTERRUPTED 	    	      
} SocketDrError;


/*------------------------------------------------------------------------ *
 *
 *	Port32: the driver interface in C (Include/Internal/socketDr.def,
 *	socketInt.def).  A socket driver is a C driver (geosdriver.h):
 *	Boolean strategy(word function, DriverRegs *r), the carry is the
 *	return value, the registers of the .def files are the fields of
 *	DriverRegs.  The function numbers are those of the .def files.
 *
 *------------------------------------------------------------------------ */

#define SOCKET_PROTO_MAJOR	7	/* DRIVER_PROTO_MAJOR+5 */
#define SOCKET_PROTO_MINOR	2	/* DRIVER_PROTO_MINOR+2 */

#define DR_SOCKET_REGISTER		0x08
#define DR_SOCKET_UNREGISTER		0x0a
#define DR_SOCKET_ALLOC_CONNECTION	0x0c
#define DR_SOCKET_LINK_CONNECT_REQUEST	0x0e
#define DR_SOCKET_DATA_CONNECT_REQUEST	0x10
#define DR_SOCKET_STOP_DATA_CONNECT	0x12
#define DR_SOCKET_STOP_LINK_CONNECT	DR_SOCKET_STOP_DATA_CONNECT
#define DR_SOCKET_DISCONNECT_REQUEST	0x14
#define DR_SOCKET_SEND_DATA		0x16
#define DR_SOCKET_STOP_SEND_DATA	0x18
#define DR_SOCKET_SEND_DATAGRAM		0x1a
#define DR_SOCKET_RESET_REQUEST		0x1c
#define DR_SOCKET_ATTACH		0x1e
#define DR_SOCKET_REJECT		0x20
#define DR_SOCKET_GET_INFO		0x22
#define DR_SOCKET_SET_OPTION		0x24
#define DR_SOCKET_GET_OPTION		0x26
#define DR_SOCKET_RESOLVE_ADDR		0x28
#define DR_SOCKET_STOP_RESOLVE		0x2a
#define DR_SOCKET_CLOSE_MEDIUM		0x2c
#define DR_SOCKET_MEDIUM_CONNECT_REQUEST 0x2e
#define DR_SOCKET_MEDIUM_ACTIVATED	0x30
#define DR_SOCKET_SET_MEDIUM_OPTION	0x32
#define DR_SOCKET_RESOLVE_LINK_LEVEL_ADDRESS 0x34

/*
 * DR_SOCKET_REGISTER: bx = domain handle, DR_dsSi = domain name,
 *	DR_farPtr = the client strategy (a SocketClientStrategy *;
 *	the asm's dx:bp), cl = SocketDriverType.
 *	Returns bx = client handle, ch = sequenced header size, cl = datagram
 *	header size, ax = SocketDrError.
 * DR_SOCKET_SEND_DATAGRAM: DR_dx = the packet (an optr, passed as the
 *	asm's dx:bp: DR_dx = handle, DR_bp = chunk), cx = size of the data,
 *	bx = client handle, ax = size of the address, DR_dsSi = address.
 * DR_SOCKET_SEND_DATA: DR_dx/DR_bp = the packet, cx = size, bx = link,
 *	ax = timeout (ticks, -1 forever), si = SocketSendMode.
 * The other functions keep the register use of the .def.
 */

typedef Boolean SocketClientStrategy(word operation, DriverRegs *r);

#define SDT_DATA	0	/* SocketDriverType */
#define SDT_LINK	1

#define SCO_GET_PROTOCOL	0x00
#define SCO_ADD_DOMAIN		0x02
#define SCO_LINK_OPENED		0x04
#define SCO_LINK_CLOSED		0x06
#define SCO_CONNECTION_CLOSED	SCO_LINK_CLOSED
#define SCO_RECEIVE_PACKET	0x08
#define SCO_CONNECT_REQUESTED	0x0a
#define SCO_CONNECT_CONFIRMED	0x0c
#define SCO_CONNECT_FAILED	0x0e
#define SCO_EXCEPTION		0x10
#define SCO_RECEIVE_URGENT_DATA	0x12
#define SCO_GET_INFO		0x14

/*
 * SCO_RECEIVE_PACKET: DR_cx = handle and DR_dx = chunk of the packet (the
 *	asm's cx:dx); returns dx:ax = space left in the receive buffer.  The
 *	packet is the library's from the call on (a packet no socket takes
 *	is freed by it); the return value is FALSE.
 */

/*
 * The other client operations keep the registers of socketInt.def, with the
 * pointers in the pointer registers: SCO_LINK_OPENED DR_dsSi = address,
 * DR_cx = its size, DR_ax = link handle, DR_bx = domain handle;
 * SCO_LINK_CLOSED/SCO_CONNECTION_CLOSED DR_ax = handle, DR_bx = domain,
 * DR_cx = SocketCloseType, DR_dx = SocketDrError; SCO_CONNECT_REQUESTED
 * DR_ax = connection handle, DR_bx = domain, DR_cx = local port, DR_dx =
 * remote port (returns TRUE when refused); SCO_CONNECT_CONFIRMED DR_ax,
 * DR_bx; SCO_CONNECT_FAILED DR_ax, DR_bx, DR_dx = error; SCO_EXCEPTION
 * DR_ax = exception, DR_bx = local port, DR_dx = domain handle;
 * SCO_RECEIVE_URGENT_DATA DR_ax = connection, DR_bx = domain, DR_cx = size,
 * DR_dsSi = data; SCO_GET_INFO (SCIT_RECV_BUF = 0) DR_dx = domain, DR_bx =
 * connection, returns the space in DR_dx:DR_ax.  SGIT_LOCAL_ADDR/
 * SGIT_REMOTE_ADDR of DR_SOCKET_GET_INFO: DR_cx = link or connection,
 * DR_farPtr = buffer, DR_dx = its size, returns the address size in DR_ax.
 */

#define SGIT_MEDIA_LIST		0x00	/* SocketGetInfoType */
#define SGIT_MEDIUM_AND_UNIT	0x02
#define SGIT_ADDR_CTRL		0x04
#define SGIT_ADDR_SIZE		0x06
#define SGIT_LOCAL_ADDR		0x08
#define SGIT_REMOTE_ADDR	0x0a
#define SGIT_MTU		0x0c
#define SGIT_PREF_CTRL		0x0e
#define SGIT_MEDIUM_CONNECTION	0x10
#define SGIT_MEDIUM_LOCAL_ADDR	0x12

/* the sequenced packet header: MbufHeader and the link or connection */
typedef struct {
    MbufHeader	SH_common;
    word	SH_link;
} SequencedHeader;

#define PT_SEQUENCED	0
#define PT_DATAGRAM	1
#define PF_LINK		0x80
#define PF_OPEN_LINK	0x04
#define PF_TYPE		0x03


/* a socket driver's DriverTable (SocketDriverInfoStruct) */
#define SDPO_CUSTOM_UI	0x0080		/* SocketDriverPrefOptions */

typedef struct {
    DriverInfoStruct	SDIS_common;
    void		*SDIS_clientStrat;
    word		SDIS_prefInfo;
    byte		SDIS_minDgramHdr;
} SocketDriverInfoStruct;


#endif /* _SOCKETDR_H_ */



