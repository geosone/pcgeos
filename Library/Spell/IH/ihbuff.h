/*
 * ihbuff.h -- Port32: the hyphenator's control block in C, beside
 * ihConstants.def (IHBuff, whose comment names this file), for
 * IH/ihCalls.goc and the engine (Open/openht.inc, IHhyp).  The field
 * names are the engine's; the asm's are in the comments.
 */
#ifndef _IHBUFF_H_
#define _IHBUFF_H_

#define INITIALIZE		0	/* IHBuff tasks */
#define HYPHENATE		1
#define TERMINATE		2

#define MAX_FILENAME_LENGTH	129
#define MAX_WORD_LENGTH		65
#define MIN_WORD_LENGTH		3
#define DISK_BLOCK_SIZE		512
#define PC_TO_DEC		1
#define MAX_HYPHENATION_POINTS	64

#define IHSUCCESS		0
#define IHFAILURE		8

typedef struct {
    word	task;				/* task */
    word	retcode;			/* retcode */
    dword	hypmap[2];			/* hypmap */
    dword	alternateMap[2];		/* alt_map */
    dword	hardHyphenMap[2];		/* hardhyp_map */
    dword	capitalMap[2];			/* cap_map */
    char	filename[MAX_FILENAME_LENGTH];	/* tab_fn */
    char	alternateSpelling[MAX_WORD_LENGTH]; /* alt_spell */
    unsigned char language;			/* lang */
    unsigned char capitalCode;			/* cap_cod */
    unsigned char mandatoryFlag;		/* mand_flag */
    unsigned char errorFlags;			/* hyperr_flags */
    unsigned char processFlags;			/* hyppro_flags */
    unsigned char initializeFlags;		/* hypinit_flags */
    MemHandle	contextH;			/* hctlbuff */
    void	*unusedContextP;		/* pctlbuff */
    unsigned char unusedDiskBuffer[DISK_BLOCK_SIZE]; /* diskbuff */
} IHBuff;

#endif
