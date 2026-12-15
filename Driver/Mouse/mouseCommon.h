/*
 * mouseCommon.h -- the common part of the C mouse drivers
 * (mouseCommon.c, after mouseCommon.asm) and what the device part of a
 * driver provides.
 *
 * As in DOS16, a driver is the common code plus a device part.  The
 * device part defines the driver table (MOUSE_DRIVER_TABLE), its
 * MouseDev* routines and MouseTestDevice/MouseSetDevice, and reports
 * the state of the mouse with MouseSendEvents; the common part sends
 * MSG_IM_PTR_CHANGE and MSG_IM_BUTTON_CHANGE to the input manager,
 * accelerates relative motion and handles the DR_MOUSE_* functions.
 */
#ifndef MOUSECOMMON_H
#define MOUSECOMMON_H

#include <geos.h>
#include <driver.h>
#include <Internal/mouseDr.h>
#include <Internal/im.h>
#include <geosdriver.h>
#include <object.h>
#include <input.h>

/* MouseButtonBits: the state MouseSendEvents gets; 1 = up (historical) */
#define MOUSE_B3	0x08
#define MOUSE_B0	0x04
#define MOUSE_B1	0x02
#define MOUSE_B2	0x01
#define MOUSE_BUTTONS_UP (MOUSE_B3 | MOUSE_B0 | MOUSE_B1 | MOUSE_B2)

Boolean MouseStrategy(word function, DriverRegs *r);

/* the driver table of a mouse driver */
#define MOUSE_DRIVER_TABLE(buttons, flags) \
    MouseDriverInfo DriverTable = { \
	{ { DRIVER_STRATEGY(MouseStrategy), DA_HAS_EXTENDED_INFO, \
	    DRIVER_TYPE_INPUT }, 0 }, \
	(buttons), 0, 0, (flags) }

/*
 * The state of the mouse: the buttons (MouseButtonBits), and the motion:
 * a change (relative) or the position (absolute: PI_absX/PI_absY to the
 * input manager, no acceleration).  Sends what changed, the motion
 * first.  Interrupt context is fine.
 */
void MouseSendEvents(byte buttons, sword x, sword y, Boolean absolute);
/* the wheel: < 0 up, > 0 down (MouseSendWheelEventNative) */
void MouseSendWheel(sbyte turns);
/* the acceleration of [input] on one relative delta (for the device parts
 * that accelerate themselves, MOUSE_DONT_ACCELERATE) */
sword MouseAccelerate(sword v);
/* a message to the output of the mouse (cx, dx, bp in IMParams): the pen
 * drivers' hard icons */
void MouseSendToOutput(Message m, word cx, word dx, word bp);
/* TRUE while DR_SUSPEND turns the device off (MOUSE_SUSPENDING) */
extern Boolean mouseSuspending;

/*
 * The device part.  MouseDevInit runs at DR_INIT, before the device is
 * set (the drivers on hardware turn it on in MouseSetDevice, as DOS16);
 * DR_UNSUSPEND is DR_INIT, MouseTestDevice and MouseSetDevice again.
 */
Boolean MouseDevInit(void);			/* carry */
Boolean MouseDevExit(void);
word MouseTestDevice(DriverRegs *r);		/* DevicePresent */
Boolean MouseSetDevice(DriverRegs *r);

/*
 * Compiled with MOUSE_HAS_RATES (DEFINITIONS of the geode), the device
 * part has the report rates it can do, ascending and ending with 255
 * (mouseRates, MOUSE_NUM_RATES of the asm), and MouseDevSetRate sets the
 * one of an index into them; without, DR_MOUSE_SET_RATE fails
 * (MOUSE_CANT_SET_RATE).  MIDDLE_IS_DOUBLE_PRESS: the middle button is a
 * double press of the left one.
 */
extern const byte mouseRates[];
extern const word mouseNumRates;
void MouseDevSetRate(word index);

/*
 * Compiled with MOUSE_CAN_BE_CALIBRATED (a digitizer), the device part has
 * the calibration of the asm (the points are Point[] = word x, y; the
 * buffer is dx:si of the asm, DR_farPtr here).  MouseGetRawCoordinate:
 * ax, bx the raw coordinate, cx, dx the adjusted one; TRUE if there is none.
 */
#ifdef MOUSE_CAN_BE_CALIBRATED
word MouseGetCalibrationPoints(void *buf);	/* the number of points */
void MouseSetCalibrationPoints(const void *buf, word count);
Boolean MouseGetRawCoordinate(DriverRegs *r);
void MouseStartCalibration(void);
void MouseStopCalibration(void);
#endif

#endif /* MOUSECOMMON_H */
