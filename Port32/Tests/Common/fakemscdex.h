/*
 * fakemscdex.h -- a stand-in for MSCDEX and a CD-ROM drive in the tests
 * of dos32 (fakemscdex.c): an INT 2Fh handler for AH 15h in the test
 * program itself (a real-mode callback of the GHAL behind a stub in the
 * interrupt vector; the other functions of INT 2Fh go on to the DOS
 * handlers).  The drive is drive 3 (D:) with an audio disk of six
 * tracks of three minutes, the first starting at 0:02:00 (Red Book).
 * Nothing touches a real drive.
 *
 * Where the GHAL has no real-mode callbacks (not dos32) FakeMscdexStart
 * fails and the library finds no MSCDEX.
 */
#ifndef FAKEMSCDEX_H
#define FAKEMSCDEX_H

#include <stdint.h>

#define FAKECD_DRIVE		3
#define FAKECD_TRACKS		6
#define FAKECD_TRACK_SECTORS	(3 * 60 * 75)

typedef struct {
    int		present;	/* a disk in the drive */
    int		doorOpen;
    int		locked;
    int		audio;		/* an audio disk (else data: one track) */
    int		state;		/* 0 stopped, 1 playing, 2 paused */
    uint32_t	pos;		/* the head: absolute sectors */
    uint32_t	playStart, playEnd;
    /* what the last requests were */
    int		lastMode;	/* of the last play */
    uint32_t	lastStart, lastCount;
    int		plays, stops, resumes, ejects, seeks, resets, closeTrays;
    uint8_t	chan[8];	/* the audio channel control: in, volume */
    int		calls;		/* the INT 2Fh calls of AH 15h */
    int		qErrors;	/* nonzero: the Q channel answers with an
				   error (a drive without one) */
} FakeCd;

extern FakeCd fakeCd;

/* the handler in, the drive with a fresh audio disk; 0 on failure */
int  FakeMscdexStart(void);
/* the vector back */
void FakeMscdexStop(void);
/* the playing head moves on by sectors (the disk's end stops it) */
void FakeCdAdvance(uint32_t sectors);
/* the absolute first sector of a track (1..6), the lead-out (7) */
uint32_t FakeCdTrackStart(int track);

#endif
