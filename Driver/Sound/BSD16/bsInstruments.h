/*
 * bsInstruments.h -- the BestSound driver's InstrumentTable
 * (bsvoice.asm), made C by sbigen (Tools/sbigen) at build
 * time.  Index: the InstrumentPatch.
 */
#ifndef BSINSTRUMENTS_H
#define BSINSTRUMENTS_H

/* SBIEnvelopeFormat (Include/Internal/soundFmt.def) */
enum {
    SBIEF_MOD_TIMBRE, SBIEF_CAR_TIMBRE,
    SBIEF_MOD_SCALING, SBIEF_CAR_SCALING,
    SBIEF_MOD_ATTACK, SBIEF_CAR_ATTACK,
    SBIEF_MOD_SUSTAIN, SBIEF_CAR_SUSTAIN,
    SBIEF_MOD_WAVE, SBIEF_CAR_WAVE,
    SBIEF_FEEDBACK,
    SBIEF_SIZE				/* 11 */
};

typedef unsigned char SBIEnvelope[SBIEF_SIZE];

extern const SBIEnvelope bsInstruments[];
extern const unsigned bsInstrumentCount;

#endif /* BSINSTRUMENTS_H */
