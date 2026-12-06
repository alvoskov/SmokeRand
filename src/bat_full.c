/**
 * @file bat_full.c
 * @brief The `full` battery of tests that runs in about 1 hour.
 *
 * @copyright
 * (c) 2024-2026 Alexey L. Voskov, Lomonosov Moscow State University.
 * alvoskov@gmail.com
 *
 * This software is licensed under the MIT license.
 */
#include "smokerand/bat_full.h"
#include "smokerand/coretests.h"
#include "smokerand/lineardep.h"
#include "smokerand/hwtests.h"
#include "smokerand/entropy.h"

#define BSPACE_C4_LO_PROPS  .lambda = 4, .get_lower = 1, .all_pairs = BSPACE_DEFAULT_PAIRS
#define BSPACE_C4_HI_PROPS  .lambda = 4, .get_lower = 0, .all_pairs = BSPACE_DEFAULT_PAIRS
#define BSPACE_C256_LO_PROPS .nsamples = 12, .get_lower = 1, .lambda = 256, .all_pairs = BSPACE_DEFAULT_PAIRS
#define BSPACE_C256_HI_PROPS .nsamples = 12, .get_lower = 0, .lambda = 256, .all_pairs = BSPACE_DEFAULT_PAIRS
#define COLLOVER_LO_PROPS .nsamples = 50, .n = COLLOVER_DEFAULT_N, .get_lower = 1
#define COLLOVER_HI_PROPS .nsamples = 50, .n = COLLOVER_DEFAULT_N, .get_lower = 0

/**
 * @brief SmokeRand `full` battery.
 * @details One-dimensional 32-bit birthday spacings test. Allows to catch
 * additive lagged  Fibonacci PRNGs. In the case of 32-bit PRNG it is equivalent
 * to `bspace32_1d'.
 *
 * The gap_inv1024 modification of gap test allows to catch some additive or 
 * subtractive lagged Fibonacci PRNGs with big lags. Also detects ChaCha12 with
 * 32-bit counter: the test consumes more than 2^36 values.
 */
BatteryExitCode battery_full(const GeneratorInfo *gen, const CallerAPI *intf,
    const BatteryOptions *opts)
{
    // Monobit frequency test options
    static const MonobitFreqOptions monobit = {.nvalues = 1ull << 28};
    // Birthday spacings tests options
    static const BSpaceNDOptions
        bspace64_1d      = {.nbits_per_dim = 64, .ndims = 1,  .nsamples = 250,  BSPACE_C4_LO_PROPS},
        bspace32_1d      = {.nbits_per_dim = 32, .ndims = 1,  .nsamples = 8192, BSPACE_C4_LO_PROPS},
        bspace32_1d_high = {.nbits_per_dim = 32, .ndims = 1,  .nsamples = 8192, BSPACE_C4_HI_PROPS},
        bspace32_2d      = {.nbits_per_dim = 32, .ndims = 2,  .nsamples = 250,  BSPACE_C4_LO_PROPS},
        bspace32_2d_high = {.nbits_per_dim = 32, .ndims = 2,  .nsamples = 250,  BSPACE_C4_HI_PROPS},
        bspace21_3d      = {.nbits_per_dim = 21, .ndims = 3,  .nsamples = 200,  BSPACE_C4_LO_PROPS},
        bspace21_3d_high = {.nbits_per_dim = 21, .ndims = 3,  .nsamples = 200,  BSPACE_C4_HI_PROPS},
        bspace16_4d      = {.nbits_per_dim = 16, .ndims = 4,  .nsamples = 200,  BSPACE_C4_LO_PROPS},
        bspace16_4d_high = {.nbits_per_dim = 16, .ndims = 4,  .nsamples = 200,  BSPACE_C4_HI_PROPS},
        bspace8_8d       = {.nbits_per_dim = 8,  .ndims = 8,  .nsamples = 200,  BSPACE_C4_LO_PROPS},
        bspace8_8d_high  = {.nbits_per_dim = 8,  .ndims = 8,  .nsamples = 200,  BSPACE_C4_HI_PROPS},
        bspace4_16d      = {.nbits_per_dim = 4,  .ndims = 16, .nsamples = 200,  BSPACE_C4_LO_PROPS},
        bspace4_16d_high = {.nbits_per_dim = 4,  .ndims = 16, .nsamples = 200,  BSPACE_C4_HI_PROPS};

    // Birthday spacings tests (lambda = 256)
    // That variants may be more sensitive to some PRNGs artefacts, e.g. grube73_mrg2
    static const BSpaceNDOptions
        bspace64_1d_c256      = {.nbits_per_dim = 64, .ndims = 1,  BSPACE_C256_LO_PROPS},
        bspace32_2d_c256      = {.nbits_per_dim = 32, .ndims = 2,  BSPACE_C256_LO_PROPS},
        bspace32_2d_c256_high = {.nbits_per_dim = 32, .ndims = 2,  BSPACE_C256_HI_PROPS},
        bspace21_3d_c256      = {.nbits_per_dim = 21, .ndims = 3,  BSPACE_C256_LO_PROPS},
        bspace21_3d_c256_high = {.nbits_per_dim = 21, .ndims = 3,  BSPACE_C256_HI_PROPS},
        bspace16_4d_c256      = {.nbits_per_dim = 16, .ndims = 4,  BSPACE_C256_LO_PROPS},
        bspace16_4d_c256_high = {.nbits_per_dim = 16, .ndims = 4,  BSPACE_C256_HI_PROPS},
        bspace8_8d_c256       = {.nbits_per_dim = 8,  .ndims = 8,  BSPACE_C256_LO_PROPS},
        bspace8_8d_c256_high  = {.nbits_per_dim = 8,  .ndims = 8,  BSPACE_C256_HI_PROPS},
        bspace4_16d_c256      = {.nbits_per_dim = 4,  .ndims = 16, BSPACE_C256_LO_PROPS},
        bspace4_16d_c256_high = {.nbits_per_dim = 4,  .ndims = 16, BSPACE_C256_HI_PROPS};

    // Birthday spacings test with decimation
    static const BSpace4x8dDecimatedOptions bs_dec = {.step = 1 << 18};

    // CollisionOver tests options
    static const CollOverNDOptions
        collover20_2d      = {.nbits_per_dim = 20, .ndims = 2, COLLOVER_LO_PROPS},
        collover20_2d_high = {.nbits_per_dim = 20, .ndims = 2, COLLOVER_HI_PROPS},
        collover13_3d      = {.nbits_per_dim = 13, .ndims = 3, COLLOVER_LO_PROPS},
        collover13_3d_high = {.nbits_per_dim = 13, .ndims = 3, COLLOVER_HI_PROPS},
        collover8_5d       = {.nbits_per_dim = 8,  .ndims = 5, COLLOVER_LO_PROPS},
        collover8_5d_high  = {.nbits_per_dim = 8,  .ndims = 5, COLLOVER_HI_PROPS},
        collover5_8d       = {.nbits_per_dim = 5,  .ndims = 8, COLLOVER_LO_PROPS},
        collover5_8d_high  = {.nbits_per_dim = 5,  .ndims = 8, COLLOVER_HI_PROPS},
        collover3_13d      = {.nbits_per_dim = 3,  .ndims = 13, COLLOVER_LO_PROPS},
        collover3_13d_high = {.nbits_per_dim = 3,  .ndims = 13, COLLOVER_HI_PROPS},
        collover2_20d      = {.nbits_per_dim = 2,  .ndims = 20, COLLOVER_LO_PROPS},
        collover2_20d_high = {.nbits_per_dim = 2,  .ndims = 20, COLLOVER_HI_PROPS};

    // Gap test
    static const GapOptions
        gap_inv8    = {.shl = 3,  .ngaps = 4000000000},
        gap_inv512  = {.shl = 9,  .ngaps =   50000000},
        gap_inv1024 = {.shl = 10, .ngaps =  100000000};
    static const Gap16Count0Options gap16_count0 = {.ngaps = 1000000000};

    // Hamming weights distribution (histogram) test
    static const HammingDistrOptions
        hw_distr = {.nvalues = 1ull << 33, .nlevels = 10};

    // Hamming weights based tests
    static const HammingOtOptions
        hw_ot_all    = {.mode = HAMMING_OT_BYTES, .nbytes = 1ull << 33},
        hw_ot_values = {.mode = HAMMING_OT_VALUES, .nbytes = 1ull << 33},
        hw_ot_low1   = {.mode = HAMMING_OT_BYTES_LOW1, .nbytes = 1ull << 33},
        hw_ot_low8   = {.mode = HAMMING_OT_BYTES_LOW8, .nbytes = 1ull << 33};

    // Hamming weights based "long" tests
    static const HammingOtLongOptions
        hw_ot_long128 = {.nvalues = 1ull << 33, .wordsize = HAMMING_OT_W128},
        hw_ot_long256 = {.nvalues = 1ull << 33, .wordsize = HAMMING_OT_W256},
        hw_ot_long512 = {.nvalues = 1ull << 33, .wordsize = HAMMING_OT_W512};

    // Linear complexity tests
    static const LinearCompOptions
        linearcomp_low  = {.nbits = 1000000, .bitpos = LINEARCOMP_BITPOS_LOW},
        linearcomp_mid  = {.nbits = 1000000, .bitpos = LINEARCOMP_BITPOS_MID},
        linearcomp_high = {.nbits = 1000000, .bitpos = LINEARCOMP_BITPOS_HIGH};

    // Matrix rank tests
    static const MatrixRankOptions
        matrixrank_4096      = {.n = 4096, .max_nbits = 64},
        matrixrank_4096_low8 = {.n = 4096, .max_nbits = 8},
        matrixrank_8192      = {.n = 8192, .max_nbits = 64},
        matrixrank_8192_low8 = {.n = 8192, .max_nbits = 8};

    // maxoft test
    static const MaxOfTOptions
        maxoft_4d  = {.t = 4,  .ntuples = 50000000, .nbins = 100000},
        maxoft_8d  = {.t = 8,  .ntuples = 50000000, .nbins = 100000},
        maxoft_16d = {.t = 16, .ntuples = 50000000, .nbins = 100000},
        maxoft_32d = {.t = 32, .ntuples = 50000000, .nbins = 100000};

    // mod3 test
    static const Mod3Options mod3 = {.nvalues = 1ull << 30, .tuple_size = 9u};

    // SumCollector test
    static const SumCollectorOptions sumcoll = {.nvalues = 20000000000};

    static const TestDescription tests[] = {
        {"monobit_freq",          monobit_freq_test_wrap, &monobit},
        {"byte_freq",             byte_freq_test_wrap, NULL},
        {"word16_freq",           word16_freq_test_wrap, NULL},
        // Birthday spacings test (lambda = 4)
        {"bspace64_1d",           bspace_nd_test_wrap, &bspace64_1d},
        {"bspace32_1d",           bspace_nd_test_wrap, &bspace32_1d},
        {"bspace32_1d_high",      bspace_nd_test_wrap, &bspace32_1d_high},
        {"bspace32_2d",           bspace_nd_test_wrap, &bspace32_2d},
        {"bspace32_2d_high",      bspace_nd_test_wrap, &bspace32_2d_high},
        {"bspace21_3d",           bspace_nd_test_wrap, &bspace21_3d},
        {"bspace21_3d_high",      bspace_nd_test_wrap, &bspace21_3d_high},
        {"bspace16_4d",           bspace_nd_test_wrap, &bspace16_4d},
        {"bspace16_4d_high",      bspace_nd_test_wrap, &bspace16_4d_high},
        {"bspace8_8d",            bspace_nd_test_wrap, &bspace8_8d},
        {"bspace8_8d_high",       bspace_nd_test_wrap, &bspace8_8d_high},
        {"bspace4_8d_dec",        bspace4_8d_decimated_test_wrap, &bs_dec},
        {"bspace4_16d",           bspace_nd_test_wrap, &bspace4_16d},
        {"bspace4_16d_high",      bspace_nd_test_wrap, &bspace4_16d_high},
        // Birthday spacings test (lambda = 256)
        {"bspace64_1d_c256",      bspace_nd_test_wrap, &bspace64_1d_c256},
        {"bspace32_2d_c256",      bspace_nd_test_wrap, &bspace32_2d_c256},
        {"bspace32_2d_c256_high", bspace_nd_test_wrap, &bspace32_2d_c256_high},
        {"bspace21_3d_c256",      bspace_nd_test_wrap, &bspace21_3d_c256},
        {"bspace21_3d_c256_high", bspace_nd_test_wrap, &bspace21_3d_c256_high},
        {"bspace16_4d_c256",      bspace_nd_test_wrap, &bspace16_4d_c256},
        {"bspace16_4d_c256_high", bspace_nd_test_wrap, &bspace16_4d_c256_high},
        {"bspace8_8d_c256",       bspace_nd_test_wrap, &bspace8_8d_c256},
        {"bspace8_8d_c256_high",  bspace_nd_test_wrap, &bspace8_8d_c256_high},
        {"bspace4_16d_c256",      bspace_nd_test_wrap, &bspace4_16d_c256},
        {"bspace4_16d_c256_high", bspace_nd_test_wrap, &bspace4_16d_c256_high},
        // Collision tests
        {"collover20_2d",         collisionover_test_wrap, &collover20_2d},
        {"collover20_2d_high",    collisionover_test_wrap, &collover20_2d_high},
        {"collover13_3d",         collisionover_test_wrap, &collover13_3d},
        {"collover13_3d_high",    collisionover_test_wrap, &collover13_3d_high},
        {"collover8_5d",          collisionover_test_wrap, &collover8_5d},
        {"collover8_5d_high",     collisionover_test_wrap, &collover8_5d_high},
        {"collover5_8d",          collisionover_test_wrap, &collover5_8d},
        {"collover5_8d_high",     collisionover_test_wrap, &collover5_8d_high},
        {"collover3_13d",         collisionover_test_wrap, &collover3_13d},
        {"collover3_13d_high",    collisionover_test_wrap, &collover3_13d_high},
        {"collover2_20d",         collisionover_test_wrap, &collover2_20d},
        {"collover2_20d_high",    collisionover_test_wrap, &collover2_20d_high},
        // Gap tests
        {"gap_inv8",              gap_test_wrap, &gap_inv8},
        {"gap_inv512",            gap_test_wrap, &gap_inv512},
        {"gap_inv1024",           gap_test_wrap, &gap_inv1024},
        {"gap16_count0",          gap16_count0_test_wrap, &gap16_count0},
        // Hamming weights based tests
        {"hamming_distr",         hamming_distr_test_wrap, &hw_distr},
        {"hamming_ot",            hamming_ot_test_wrap, &hw_ot_all},
        {"hamming_ot_low1",       hamming_ot_test_wrap, &hw_ot_low1},
        {"hamming_ot_low8",       hamming_ot_test_wrap, &hw_ot_low8},
        {"hamming_ot_values",     hamming_ot_test_wrap, &hw_ot_values},
        {"hamming_ot_u128",       hamming_ot_long_test_wrap, &hw_ot_long128},
        {"hamming_ot_u256",       hamming_ot_long_test_wrap, &hw_ot_long256},
        {"hamming_ot_u512",       hamming_ot_long_test_wrap, &hw_ot_long512},
        // Linear complexity/matrix rank tests
        {"linearcomp_high",       linearcomp_test_wrap, &linearcomp_high},
        {"linearcomp_mid",        linearcomp_test_wrap, &linearcomp_mid},
        {"linearcomp_low",        linearcomp_test_wrap, &linearcomp_low},
        {"matrixrank_4096",       matrixrank_test_wrap, &matrixrank_4096},
        {"matrixrank_4096_low8",  matrixrank_test_wrap, &matrixrank_4096_low8},
        {"matrixrank_8192",       matrixrank_test_wrap, &matrixrank_8192},
        {"matrixrank_8192_low8",  matrixrank_test_wrap, &matrixrank_8192_low8},
        // Max-of-t tests
        {"maxoft_4d",             maxoft_test_wrap,     &maxoft_4d},
        {"maxoft_8d",             maxoft_test_wrap,     &maxoft_8d},
        {"maxoft_16d",            maxoft_test_wrap,     &maxoft_16d},
        {"maxoft_32d",            maxoft_test_wrap,     &maxoft_32d},
        // Other tests
        {"mod3",                  mod3_test_wrap,       &mod3},
        {"sumcollector",          sumcollector_test_wrap, &sumcoll},
        {NULL, NULL, NULL}
    };

    const TestsBattery bat = {
        "full", tests
    };
    if (gen != NULL) {
        return TestsBattery_run(&bat, gen, intf, opts);
    } else {
        TestsBattery_print_info(&bat);
        return BATTERY_PASSED;
    }
}

// For unity builds
#undef BSPACE_C4_LO_PROPS
#undef BSPACE_C4_HI_PROPS
#undef BSPACE_C256_LO_PROPS
#undef BSPACE_C256_HI_PROPS
#undef COLLOVER_LO_PROPS
#undef COLLOVER_HI_PROPS
