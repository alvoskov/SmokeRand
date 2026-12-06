/**
 * @file tf0mwc32.c
 * @brief Tf0mwc32 is a high-quality combined PRNG inspired by SuperDuper
 * generators family developed by G.Marsaglia.
 * @details Differences from SuperDuper:
 *
 * 1. Klimov-Shamir "crazy" T-function TF0 instead of LCG.
 * 2. mwc instead of xorshift32
 *
 * SmokeRand 0.53: passes `full`
 * PractRand 0.96: >= 16 TiB
 * TestU01: SmallCrush, Crush, BigCrush
 *
 * @copyright
 * (c) 2026 Alexey L. Voskov, Lomonosov Moscow State University.
 * alvoskov@gmail.com
 *
 * This software is licensed under the MIT license.
 */
#include "smokerand/cinterface.h"

PRNG_CMODULE_PROLOG

/**
 * @brief Tf0Mwc32 PRNG state
 */
typedef struct {
    uint32_t tf;  ///< TF0 part
    uint32_t mwc; ///< MWC (multiply-with-carry) part
} Tf0Mwc32State;


static inline uint64_t get_bits_raw(Tf0Mwc32State *obj)
{
    const uint32_t out = rotl32(obj->tf, 4) + obj->mwc;
    obj->tf += obj->tf * obj->tf | 0x4005U;
    obj->mwc = 63777U * (obj->mwc & 0xFFFFU) + (obj->mwc >> 16);
    return out ^ (out >> 16);
}


static void *create(const CallerAPI *intf)
{
    Tf0Mwc32State *obj = intf->malloc(sizeof(Tf0Mwc32State));
    obj->tf = intf->get_seed32();
    obj->mwc = intf->get_seed32() >> 1;
    if (obj->mwc == 0) {
        obj->mwc = 0xDEADBEEF;
    }
    return obj;
}

MAKE_UINT32_PRNG("Tf0mwc32", NULL)
