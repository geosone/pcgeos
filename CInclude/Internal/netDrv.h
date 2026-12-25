/*
 * netDrv.h -- the network driver interface and the rest of the net
 * library's API in Port32 (the C form of Include/Internal/netDr.def and
 * of the parts of Include/net.def that CInclude/net.h does not have;
 * Port32/ABI.md section 13fx).
 *
 * A network driver is a driver (type "driver, single, system") in the
 * directory SYSTEM/NET.  The net library loads the drivers named by
 * the key "InitDrivers" of the category "Net library" of the init file.
 * Each driver registers a domain with NetRegisterDomain from its
 * DR_INIT and unregisters it from its DR_EXIT.  The library calls the
 * strategy routine of the default domain (the key "DomainName") with the
 * function in `function' and the registers in DriverRegs
 * (CInclude/geosdriver.h); the strategy routine returns the carry flag.
 *
 * Registers (the .def file's register use; a "cx:dx" far pointer is
 * DR_farPtr, "ds:si" is DR_dsSi, "es:di" DR_esDi, "es:si" DR_esSi, a
 * structure on the stack "ss:bp" or "ss:bx" is DR_bpPtr):
 *
 * DR_NET_USER_FUNCTION   al = NetUserFunction (DR_ax)
 *   NUF_GET_LOGIN_NAME        ds:si buffer
 *   NUF_GET_FULL_NAME         ds:si login name, cx:dx buffer
 *   NUF_ENUM_CONNECTED_USERS  ds:si NetEnumCallbackData
 *   NUF_VERIFY_PASSWORD       ss:bp NetVerifyPasswordParams, dl length of
 *                             the name, dh of the password; ax =
 *                             NetWareReturnCode
 *   NUF_GET_CONNECTION_NUMBER cx = the number
 *   NUF_CHECK_IF_IN_GROUP     ds:si user, cx:dx group; carry set: not
 *                             in the group or an error, ax = NetError
 *   NUF_ENUM_USERS            ds:si NetEnumCallbackData
 * DR_NET_SEMAPHORE_FUNCTION  al = NetSemaphoreFunction
 *   NSF_OPEN   ds:si name, cx initial value, dx poll interval, bx psp;
 *              cx = handle
 *   NSF_P      cx handle, dx timeout; carry set: timeout
 *   NSF_V, NSF_CLOSE  cx handle
 * DR_NET_GET_DEFAULT_CONNECTION_ID  al = the ID
 * DR_NET_GET_SERVER_NAME_TABLE      ds:si = the table
 * DR_NET_GET_CONNECTION_ID_TABLE    es:si = the table
 * DR_NET_SCAN_FOR_SERVER   cx:dx (cx high, dx low) object ID, ds:si
 *                          name buffer; cx:dx = new ID, al = return code
 * DR_NET_SERVER_ATTACH     ds:si server; al = return code
 * DR_NET_SERVER_LOGIN      ss:bx (DR_bpPtr) NetServerLoginFrame; al
 * DR_NET_SERVER_LOGOUT     ds:si server; al
 * DR_NET_SERVER_CHANGE_USER_PASSWORD  ss:bx NetServerChangeUserPasswordFrame
 * DR_NET_SERVER_VERIFY_USER_PASSWORD  ds:si server, es:di (the asm's ax:bx)
 *                          login name, cx:dx password; al
 * DR_NET_SERVER_GET_NET_ADDR, DR_NET_SERVER_GET_WS_NET_ADDR
 *                          ds:si server, cx:dx NovellNodeSocketAddr
 * DR_NET_MAP_DRIVE         ds:si path, cx:dx drive name, bl letter; al
 * DR_NET_UNMAP_DRIVE       bl letter; al
 * DR_NET_MESSAGING         al = NetMessagingFunction
 *   NMF_OPEN_PORT     ds:si PortInfoStruct, cx its size; bx = token
 *   NMF_CLOSE_PORT    bx token
 *   NMF_CREATE_SOCKET bx port, cx socket ID, bp destination ID, ds:dx
 *                     callback (DR_farPtr), si the data for the callback;
 *                     ax = socket token, bx = semaphore (no callback)
 *   NMF_DESTROY_SOCKET  bx port, dx socket
 *   NMF_CALL_SERVICE  bx port, dx socket, cx size, ds:si buffer, bp data
 *   NMF_SET_TIMEOUT   bx port, dx socket, cx timeout
 * DR_NET_PRINT_FUNCTION    al = NetPrintFunction
 *   NPF_ENUM_PRINT_QUEUES   ds:si NetEnumCallbackData
 *   NPF_START_CAPTURE       bx port, cx:dx queue name
 *   NPF_CANCEL_CAPTURE, NPF_END_CAPTURE, NPF_FLUSH_CAPTURE   bx port
 *   NPF_GET_CAPTURE_QUEUE   bx port, ds:si buffer
 *   NPF_SET_BANNER, NPF_GET_BANNER  ds:si text
 *   NPF_SET_BANNER_STATUS   bx status;  NPF_GET_BANNER_STATUS  bx = status
 *   NPF_SET_TIMEOUT         bx timeout; NPF_GET_TIMEOUT  bx = timeout
 * DR_NET_OBJECT_FUNCTION   al = NetObjectFunction
 *   NOF_READ_PROPERTY_VALUE ss:bx NetObjectReadPropertyValueStruct
 *   NOF_ENUM_PROPERTIES     ds:si NetEnumCallbackData
 * DR_NET_TEXT_MESSAGE_FUNCTION  al = NetTextMessageFunction
 *   NTMF_SEND_MESSAGE ds:si user name, cx:dx message
 *   NTMF_POLL_FOR_MESSAGE ds:si buffer; carry set: a message (or an
 *                     error with ax = NetError)
 * DR_NET_GET_VOLUME_NAME   ds:si buffer, dl volume number
 * DR_NET_GET_DRIVE_CURRENT_PATH  ds:si buffer, dl drive letter; al
 * DR_NET_GET_STATION_ADDRESS     cx, bx, ax = the address
 *
 * DR_NET_INITIALIZE_HECB and DR_NET_SEND_HECB belong to NetObjMessage
 * (the IPX packet machinery, hecb.asm and msg.asm), which is not
 * ported (ABI.md 13fx).
 */
#ifndef NETDRV_H
#define NETDRV_H

#include <geos.h>
#include <driver.h>
#include <geosdriver.h>
#include <net.h>

/* NetDriverFunction: DriverFunction (init, exit, suspend, unsuspend)
 * and the net functions after them */
typedef enum {
    DR_NET_USER_FUNCTION = DR_UNSUSPEND + 2,
    DR_NET_INITIALIZE_HECB = DR_NET_USER_FUNCTION + 2,
    DR_NET_SEND_HECB = DR_NET_INITIALIZE_HECB + 2,
    DR_NET_SEMAPHORE_FUNCTION = DR_NET_SEND_HECB + 2,
    DR_NET_GET_DEFAULT_CONNECTION_ID = DR_NET_SEMAPHORE_FUNCTION + 2,
    DR_NET_GET_SERVER_NAME_TABLE = DR_NET_GET_DEFAULT_CONNECTION_ID + 2,
    DR_NET_GET_CONNECTION_ID_TABLE = DR_NET_GET_SERVER_NAME_TABLE + 2,
    DR_NET_SCAN_FOR_SERVER = DR_NET_GET_CONNECTION_ID_TABLE + 2,
    DR_NET_SERVER_ATTACH = DR_NET_SCAN_FOR_SERVER + 2,
    DR_NET_SERVER_LOGIN = DR_NET_SERVER_ATTACH + 2,
    DR_NET_SERVER_LOGOUT = DR_NET_SERVER_LOGIN + 2,
    DR_NET_SERVER_CHANGE_USER_PASSWORD = DR_NET_SERVER_LOGOUT + 2,
    DR_NET_SERVER_VERIFY_USER_PASSWORD = DR_NET_SERVER_CHANGE_USER_PASSWORD + 2,
    DR_NET_SERVER_GET_NET_ADDR = DR_NET_SERVER_VERIFY_USER_PASSWORD + 2,
    DR_NET_SERVER_GET_WS_NET_ADDR = DR_NET_SERVER_GET_NET_ADDR + 2,
    DR_NET_MAP_DRIVE = DR_NET_SERVER_GET_WS_NET_ADDR + 2,
    DR_NET_MESSAGING = DR_NET_MAP_DRIVE + 2,
    DR_NET_PRINT_FUNCTION = DR_NET_MESSAGING + 2,
    DR_NET_OBJECT_FUNCTION = DR_NET_PRINT_FUNCTION + 2,
    DR_NET_TEXT_MESSAGE_FUNCTION = DR_NET_OBJECT_FUNCTION + 2,
    DR_NET_GET_VOLUME_NAME = DR_NET_TEXT_MESSAGE_FUNCTION + 2,
    DR_NET_GET_DRIVE_CURRENT_PATH = DR_NET_GET_VOLUME_NAME + 2,
    DR_NET_GET_STATION_ADDRESS = DR_NET_GET_DRIVE_CURRENT_PATH + 2,
    DR_NET_UNMAP_DRIVE = DR_NET_GET_STATION_ADDRESS + 2
} NetDriverFunction;

/* DR_NET_USER_FUNCTION */
typedef enum {
    NUF_GET_LOGIN_NAME = 0,
    NUF_GET_FULL_NAME = 2,
    NUF_ENUM_CONNECTED_USERS = 4,
    NUF_VERIFY_PASSWORD = 6,
    NUF_GET_CONNECTION_NUMBER = 8,
    NUF_CHECK_IF_IN_GROUP = 10,
    NUF_ENUM_USERS = 12
} NetUserFunction;

typedef struct {
    char *NVPP_loginName;
    char *NVPP_password;
} NetVerifyPasswordParams;

/* DR_NET_SEMAPHORE_FUNCTION */
typedef enum {
    NSF_OPEN = 0,
    NSF_P = 2,
    NSF_V = 4,
    NSF_CLOSE = 6
} NetSemaphoreFunction;

typedef struct {
    char *NSLF_serverName;
    char *NSLF_userName;
    char *NSLF_password;
    byte NSLF_reopenFiles;
} NetServerLoginFrame;

typedef struct {
    char *NSCUPF_serverName;
    char *NSCUPF_userName;
    char *NSCUPF_oldPassword;
    char *NSCUPF_newPassword;
} NetServerChangeUserPasswordFrame;

/* DR_NET_MESSAGING */
typedef enum {
    NMF_OPEN_PORT = 0,
    NMF_CLOSE_PORT = 2,
    NMF_CREATE_SOCKET = 4,
    NMF_DESTROY_SOCKET = 6,
    NMF_CALL_SERVICE = 8,
    NMF_SET_TIMEOUT = 10
} NetMessagingFunction;

/* DR_NET_PRINT_FUNCTION */
typedef enum {
    NPF_ENUM_PRINT_QUEUES = 0,
    NPF_START_CAPTURE = 2,
    NPF_CANCEL_CAPTURE = 4,
    NPF_END_CAPTURE = 6,
    NPF_FLUSH_CAPTURE = 8,
    NPF_GET_CAPTURE_QUEUE = 10,
    NPF_SET_BANNER = 12,
    NPF_GET_BANNER = 14,
    NPF_SET_BANNER_STATUS = 16,
    NPF_GET_BANNER_STATUS = 18,
    NPF_SET_TIMEOUT = 20,
    NPF_GET_TIMEOUT = 22
} NetPrintFunction;

/* DR_NET_OBJECT_FUNCTION */
typedef enum {
    NOF_READ_PROPERTY_VALUE = 0,
    NOF_ENUM_PROPERTIES = 2
} NetObjectFunction;

/* DR_NET_TEXT_MESSAGE_FUNCTION */
typedef enum {
    NTMF_SEND_MESSAGE = 0,
    NTMF_POLL_FOR_MESSAGE = 2
} NetTextMessageFunction;

/* NetError (Include/net.def) */
typedef enum {
    NET_STATUS_OK = 0,
    NET_ERROR_DRIVER_NOT_FOUND,
    NET_ERROR_PRINT_QUEUE_NOT_FOUND,
    NET_ERROR_UNSUPPORTED_FUNCTION,
    NET_ERROR_INSUFFICIENT_MEMORY,
    NET_ERR_WRONG_BAUD_RATE,
    NET_ERR_INVALID_PORT_TOKEN,
    NET_ERR_INVALID_SOCKET_TOKEN,
    NET_ERR_SOCKET_ID_IN_USE,
    NET_ERR_PORT_IN_USE,
    NET_ERR_INVALID_PORT,
    NET_ERR_REPLY_ERROR,
    NET_ERR_SEND_TIMEOUT,
    NET_ERR_INVALID_DRIVER_FUNCTION
} NetError;

#define NET_USER_FULL_NAME_BUFFER_SIZE	48
#define NET_BANNER_TEXT_SIZE		14
#define NET_OBJECT_NAME_SIZE		48
#define NET_PROPERTY_NAME_SIZE		16
#define NET_TEXT_MESSAGE_BUFFER_SIZE	64
#define NET_STATION_ADDRESS_SIZE	6
#define NET_SEMAPHORE_NAME_LENGTH	125	/* NW_SEMAPHORE_NAME_LENGTH+1 */
#define NL_MAX_DOMAIN_NAME_LENGTH	18

typedef char NetUserFullName[NET_USER_FULL_NAME_BUFFER_SIZE];
typedef char NetBannerText[NET_BANNER_TEXT_SIZE];

typedef word NetObjectType;
#define NOT_USER		0x0100
#define NOT_USER_GROUP		0x0200
#define NOT_PRINT_QUEUE		0x0300
#define NOT_FILE_SERVER		0x0400
#define NOT_WILD		0xFFFF

typedef struct {
    NetObjectType NORPVS_objectType;
    char *NORPVS_objectName;
    char *NORPVS_propertyName;
    char *NORPVS_buffer;
    word NORPVS_bufferSize;
} NetObjectReadPropertyValueStruct;

/* NetEnum: what the driver gets in ds:si and passes to NetEnumCallback
 * for each element (a null-terminated string in NECD_curElement) */
typedef struct {
    NetEnumBufferType NEP_bufferType;
} NetEnumParams;

typedef struct {
    MemHandle		NECD_handle;
    NetEnumParams	NECD_params;
    optr		NECD_buffer;	/* the chunk array */
    char		*NECD_curElement;
    NetDriverFunction	NECD_netDriverFunction;
    byte		NECD_netDriverSubFunc;
} NetEnumCallbackData;

/*
 * The callback of NMF_CREATE_SOCKET (DR_farPtr): `data' with `size' bytes
 * (0: the socket is destroyed; SOCKET_HEARTBEAT: the size -1), the
 * extra data word of the message and the word the driver got in si.
 */
typedef void NetMsgDriverCallback(char *data, word size, word extraData,
				  word driverData);

/* for the drivers */
extern Boolean	/* TRUE: error */
    _pascal NetRegisterDomain(const char *domain, DriverStrategy *strategy,
			      GeodeHandle driver);
extern Boolean
    _pascal NetUnregisterDomain(const char *domain);
extern Boolean	/* TRUE: out of memory */
    _pascal NetEnumCallback(NetEnumCallbackData *data);

/*
 * The functions of the library that CInclude/net.h does not declare.  The
 * Boolean is the carry flag (TRUE: error); *error (if not NULL) gets ax
 * as the asm returned it.
 */
extern Boolean _pascal NetUserGetFullName(const char *loginName,
					   char *fullName, word *error);
extern void _pascal NetVAllSem(MemHandle semHandle);
extern void _pascal NetInfoSem(MemHandle semHandle);
extern ChunkHandle _pascal NetPrintEnumPrintQueues(NetEnumBufferType bt,
						    MemHandle mh);
extern Boolean _pascal NetPrintStartCapture(word port, const char *queue,
					     word *error);
extern Boolean _pascal NetPrintCancelCapture(word port, word *error);
extern Boolean _pascal NetPrintFlushCapture(word port, word *error);
extern Boolean _pascal NetPrintEndCapture(word port, word *error);
extern Boolean _pascal NetPrintGetCaptureQueue(word port, char *buffer,
						word *error);
extern void _pascal NetPrintSetBanner(const char *text);
extern void _pascal NetPrintGetBanner(char *buffer);
extern void _pascal NetPrintSetBannerStatus(int status);
extern word _pascal NetPrintGetBannerStatus(void);
extern void _pascal NetPrintSetTimeout(int timeout);
extern word _pascal NetPrintGetTimeout(void);
extern Boolean _pascal NetObjectReadPropertyValue(
    NetObjectReadPropertyValueStruct *params);
extern ChunkHandle _pascal NetObjectEnumProperties(NetEnumBufferType bt,
						    MemHandle mh);
extern Boolean _pascal NetTextMessageSend(const char *user,
					   const char *message);
extern Boolean _pascal NetTextMessagePoll(char *buffer);
extern void _pascal NetGetVolumeName(char *buffer, byte volume);
extern byte _pascal NetGetDriveCurrentPath(char *buffer, char driveLetter);
extern void _pascal NetGetStationAddress(word *a, word *b, word *c);

#endif
