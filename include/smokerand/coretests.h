/**
 * @file coretests.h
 * @brief The key tests for testings PRNGs: frequency tests, Marsaglia's
 * birthday spacings and monkey tests, Knuth's gap test.
 *
 * @copyright
 * (c) 2024-2026 Alexey L. Voskov, Lomonosov Moscow State University.
 * alvoskov@gmail.com
 *
 * This software is licensed under the MIT license.
 */
#ifndef __SMOKERAND_CORETESTS_H
#define __SMOKERAND_CORETESTS_H
#include "smokerand/core.h"

#define BSPACE_DEFAULT_PAIRS 0

/**
 * @brief Options for n-dimensional birthday spacings tests.
 */
typedef struct {
    unsigned int nbits_per_dim; ///< Number of bits per dimension.
    unsigned int ndims; ///< Number of dimensions.
    unsigned long nsamples; ///< Number of samples.
    unsigned int lambda; ///< Expected number of collisions per sample.
    int get_lower; ///< 0/1 - use lower/higher part of PRNG output.
    int all_pairs; ///< 0/1 - use DIEHARD/Klykova test statistic.
} BSpaceNDOptions;


/**
 * @brief Options for n-dimensional collision over tests.
 */
typedef struct {
    unsigned int nbits_per_dim; ///< Number of bits per dimension.
    unsigned int ndims; ///< Number of dimensions.
    unsigned long nsamples; ///< Number of samples.
    unsigned long n; ///< Sample length.
    int get_lower; ///< 0/1 - use lower/higher part of PRNG output.
} CollOverNDOptions;

enum {
    COLLOVER_DEFAULT_N = 50000000
};


/**
 * @brief Options for gap test.
 * @details Recommended options:
 *
 * - shl = 9, ngaps = 1e7
 * - shl = 10, ngaps = 1e7
 * - shl = 10, ngaps = 1e8
 */
typedef struct {
    unsigned int shl; ///< Gap is [0; 2^{-shl})
    unsigned long long ngaps; ///< Number of gaps
} GapOptions;

/**
 * @brief Options for gap16_count0 test.
 */
typedef struct {
    unsigned long long ngaps;
} Gap16Count0Options;

/**
 * @brief Settings for frequencies of n-bit words test.
 * @details Recommended settings:
 *
 * - for bytes: {8, 256, 4096}
 * - for 16-bit words: {16, 16, 4096}
 */
typedef struct {
    unsigned int bits_per_word; ///< Bits per word
    unsigned int average_freq; ///< Average frequency for a bin
    size_t nblocks; ///< Number of blocks for K.-S. criterion
} NBitWordsFreqOptions;

/**
 * @brief Options for birthday spacings test with decimation.
 */
typedef struct {
    unsigned long step;
} BSpace4x8dDecimatedOptions;

/**
 * @brief Options for mod3 test.
 * @details It is recommended to use samples with at least 2^27 values
 * and set the tuple_size value to 9.
 */
typedef struct {
    unsigned long long nvalues; ///< Number of values (sample size)
    unsigned int tuple_size; ///< Number of elements in the tuple.
} Mod3Options;

/**
 * @brief Monobit frequency test options.
 * @details A recommended sample size (nvalues) is 2^28.
 */
typedef struct {
    unsigned long long nvalues; ///< Number of pseudorandom values in the sample.
} MonobitFreqOptions;


/**
 * @brief Sumcollector test options.
 * @details A recommended sample size (nvalues) is 20e9
 */
typedef struct {
    unsigned long long nvalues; ///< Number of pseudorandom values in the sample.
} SumCollectorOptions;

/**
 * @brief MaxOfT test options.
 */
typedef struct {
    unsigned int t;
    unsigned long long ntuples;
    unsigned long nbins;
} MaxOfTOptions;


TestResults bspace_nd_test(GeneratorState *obj, const BSpaceNDOptions *opts);
TestResults bspace4_8d_decimated_test(GeneratorState *obj, unsigned long step);
TestResults collisionover_test(GeneratorState *obj, const CollOverNDOptions *opts);
TestResults gap_test(GeneratorState *obj, const GapOptions *opts);
TestResults gap16_count0_test(GeneratorState *obj, unsigned long long ngaps);
TestResults maxoft_test(GeneratorState *obj, const MaxOfTOptions *opts);
TestResults sumcollector_test(GeneratorState *obj, const SumCollectorOptions *opts);
TestResults mod3_test(GeneratorState *obj, const Mod3Options *opts);
TestResults monobit_freq_test(GeneratorState *obj, const MonobitFreqOptions *opts);
TestResults nbit_words_freq_test(GeneratorState *obj,
    const NBitWordsFreqOptions *opts);
TestResults byte_freq_test(GeneratorState *obj);
TestResults word16_freq_test(GeneratorState *obj);

// Extended statistics for the birthday spacings test

/**
 * @brief Total variation distances for the birthday spacings test
 */
typedef struct {
    double tvd_total;
    double tvd_tail;
    double chi2emp;
    unsigned long chi2emp_df;
    double chi2emp_pvalue;
} BSpaceHistogramMetrics;


typedef struct {
    unsigned long long eqcmp;  ///< DIEHARD type statistics
    unsigned long long npairs; ///< Klykova-2002 type statistics
} BSpaceNPairs;


typedef struct {
    double eqcmp;
    double eqcmp_corr;
    double npairs;
} BSpaceNPairsPValue;


#define BSPACE_NPAIRS_EMPTY {.eqcmp = 0, .npairs = 0}

/**
 * @brief Detailed statistics for the birthday spacings test multiple runs.
 */
typedef struct {
    // Some basic statistics
    double lambda; ///< \f$ \frac{m^3}{4n} \f$
    double lambda_corr; ///< \f$ \frac{m(m-1)(m-2)}{4n} \f$
    BSpaceNPairs total; ///< Total number of pairs
    BSpaceNPairsPValue total_p; ///< P-values for total number of pairs
    BSpaceNPairsPValue total_cdf; ///< (1 - p) for total number of pairs
    // Extended statistics for asymptotic behaviour control
    int is_hm_valid; ///< Is "Histogram metrics" block valid
    BSpaceHistogramMetrics eqcmp;
    BSpaceHistogramMetrics eqcmp_corr;
    BSpaceHistogramMetrics npairs;
} BSpaceStats;

void BSpaceHistogramMetrics_init(BSpaceHistogramMetrics *obj,
    const unsigned long long *freq, size_t nbins, double lambda);
void BSpaceStats_print(const BSpaceStats *obj, const CallerAPI *intf);
BSpaceStats bspace32_nd_test(GeneratorState *obj, const BSpaceNDOptions *opts);
BSpaceStats bspace64_nd_test(GeneratorState *obj, const BSpaceNDOptions *opts);

// Unified interfaces that can be used for batteries composition
TestResults monobit_freq_test_wrap(GeneratorState *obj, const void *udata);
TestResults nbit_words_freq_test_wrap(GeneratorState *obj, const void *udata);
TestResults byte_freq_test_wrap(GeneratorState *obj, const void *udata);
TestResults word16_freq_test_wrap(GeneratorState *obj, const void *udata);
TestResults bspace_nd_test_wrap(GeneratorState *obj, const void *udata);
TestResults bspace4_8d_decimated_test_wrap(GeneratorState *obj, const void *udata);
TestResults collisionover_test_wrap(GeneratorState *obj, const void *udata);
TestResults gap_test_wrap(GeneratorState *obj, const void *udata);
TestResults gap16_count0_test_wrap(GeneratorState *obj, const void *udata);
TestResults maxoft_test_wrap(GeneratorState *obj, const void *udata);
TestResults mod3_test_wrap(GeneratorState *obj, const void *udata);
TestResults sumcollector_test_wrap(GeneratorState *obj, const void *udata);
#endif // __SMOKERAND_CORETESTS_H
