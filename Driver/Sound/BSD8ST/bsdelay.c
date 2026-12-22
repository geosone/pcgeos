/*
 * bsdelay.c -- busy waits of microseconds (the C port of bsdelay.asm
 * and bstimer.asm, the same code as the Sound Blaster driver's): the
 * 8253's timer 2 counts down at 1.19 MHz; a delay polls it until it
 * went down so many ticks.
 */
#include "bsd8st.h"
/* InitMicroTimer: timer 2 a rate generator over the whole count, its
 * gate on, its output not to the speaker */
void InitMicroTimer(void)
{
    byte b;

    ghal_io_out8(I8253_MODE, TT_TIMER_2 | TRL_WORD | TM_RATE_GEN |
		 TC_BINARY);
    ghal_io_out8(I8253_COUNTER2, 0xff);
    ghal_io_out8(I8253_COUNTER2, 0xff);
    b = ghal_io_in8(I8255_PORT_B);
    b = (byte) ((b | 0x01) & 0xfd);
    ghal_io_out8(I8255_PORT_B, b);
}

static word ReadTimer2(void)
{
    word v;

    ghal_io_out8(I8253_MODE, TT_TIMER_2 | TRL_LATCH | TM_RATE_GEN |
		 TC_BINARY);
    v = ghal_io_in8(I8253_COUNTER2);
    return (word) (v | (ghal_io_in8(I8253_COUNTER2) << 8));
}

/* MicroDelay: ticks of the timer (TICKS_PER_MICRO a microsecond) */
void MicroDelay(word ticks)
{
    word start = ReadTimer2();

    while ((word) (start - ReadTimer2()) < ticks)
	;
}
