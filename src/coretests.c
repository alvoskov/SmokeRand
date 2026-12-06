/**
 * @file coretests.c
 * @brief The key tests for testings PRNGs: frequency tests, Marsaglia's
 * birthday spacings and monkey tests, Knuth's gap test. Also includes
 * the mod3 test from gjrand.
 *
 * @copyright
 * (c) 2024-2026 Alexey L. Voskov, Lomonosov Moscow State University.
 * alvoskov@gmail.com
 *
 * This software is licensed under the MIT license.
 */
#include "smokerand/coretests.h"
#include "smokerand/specfuncs.h"
#include <math.h>
#include <float.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/////////////////////////////////////////////////
///// Birthday spacings test implementation /////
/////////////////////////////////////////////////


/**
 * @brief Make non-overlapping 64-bit tuples (points in n-dimensional space)
 * for birthday spacings test. It may use either higher or lower bits.
 */
static inline void bspace_make_tuples64(const BSpaceNDOptions *opts,
    const GeneratorInfo *gi, void *state, uint64_t *u, size_t len)
{
    if (opts->get_lower) {
        // Take lower bits
        uint64_t mask;
        if (opts->nbits_per_dim == 64) {
            mask = 0xFFFFFFFFFFFFFFFF;
        } else {
            mask = (1ull << opts->nbits_per_dim) - 1ull;
        }
        for (size_t j = 0; j < len; j++) {
            u[j] = 0;
            for (size_t k = 0; k < opts->ndims; k++) {
                u[j] <<= opts->nbits_per_dim;
                u[j] |= gi->get_bits(state) & mask;
            }
        }
    } else {
        // Take higher bits
        unsigned int shl = gi->nbits - opts->nbits_per_dim;
        for (size_t j = 0; j < len; j++) {
            u[j] = 0;
            for (size_t k = 0; k < opts->ndims; k++) {
                u[j] <<= opts->nbits_per_dim;
                u[j] |= gi->get_bits(state) >> shl;
            }
        }
    }
}


/**
 * @brief Make non-overlapping 32-bit tuples (points in n-dimensional space)
 * for birthday spacings test. It may use either higher or lower bits.
 */
static inline void bspace_make_tuples32(const BSpaceNDOptions *opts,
    const GeneratorInfo *gi, void *state, uint32_t *u, size_t len)
{
    if (opts->get_lower) {
        // Take lower bits
        uint64_t mask;
        if (opts->nbits_per_dim == 32) {
            mask = 0xFFFFFFFF;
        } else {
            mask = (1ull << opts->nbits_per_dim) - 1ull;
        }
        for (size_t j = 0; j < len; j++) {
            u[j] = 0;
            for (size_t k = 0; k < opts->ndims; k++) {
                u[j] <<= opts->nbits_per_dim;
                u[j] |= (uint32_t) (gi->get_bits(state) & mask);
            }
        }
    } else {
        // Take higher bits
        unsigned int shl = gi->nbits - opts->nbits_per_dim;
        for (size_t j = 0; j < len; j++) {
            u[j] = 0;
            for (size_t k = 0; k < opts->ndims; k++) {
                u[j] <<= opts->nbits_per_dim;
                u[j] |= (uint32_t) (gi->get_bits(state) >> shl);
            }
        }
    }
}

static inline unsigned long long
ullong_add_sat(unsigned long long sum, unsigned long long x)
{
    const unsigned long long sum_new = sum + x;
    return (sum_new < sum) ? ULLONG_MAX : sum_new;
}

/**
 * @brief DIEHARD/TestU01 variant: just return eqcmp, Klykova-2002 (more
 * accurate statistics): return (eqcmp + 1) * eqcmp / 2 with overflow
 * protection.
 */
static inline unsigned long long
bspace_eqcmp_to_npairs(unsigned long long eqcmp)
{
    if (eqcmp >= 1ULL << 32) {
        return ULLONG_MAX;
    } else {
        return (eqcmp + 1) * eqcmp / 2;
    }
}

static inline void BSpaceNPairs_add(BSpaceNPairs *to, const BSpaceNPairs *from)
{
    to->eqcmp  = ullong_add_sat(to->eqcmp,  from->eqcmp);
    to->npairs = ullong_add_sat(to->npairs, from->npairs);
}


#define BSPACE_GET_NPAIRS_FUNC_TPL(suffix, type) \
static BSpaceNPairs bspace_get_npairs##suffix(type *x, size_t len) \
{ \
    BSpaceNPairs ans = BSPACE_NPAIRS_EMPTY; \
    unsigned long long eqcmp_cur = 0; \
    if (len < 2) { \
        return ans; \
    } \
    fastsort##suffix(x, len); \
    for (size_t i = 0; i < len - 1; i++) { \
        x[i] = x[i + 1] - x[i]; \
    } \
    fastsort##suffix(x, len - 1); \
    for (size_t i = 0; i < len - 2; i++) { \
        if (x[i] == x[i + 1]) { \
            eqcmp_cur++; ans.eqcmp++; \
        } else if (eqcmp_cur > 0) { \
            ans.npairs = ullong_add_sat(ans.npairs, bspace_eqcmp_to_npairs(eqcmp_cur)); \
            eqcmp_cur = 0; \
        } \
    } \
    ans.npairs = ullong_add_sat(ans.npairs, bspace_eqcmp_to_npairs(eqcmp_cur)); \
    return ans; \
}

BSPACE_GET_NPAIRS_FUNC_TPL(32, uint32_t)
BSPACE_GET_NPAIRS_FUNC_TPL(64, uint64_t)

/**
 * @brief Calculates sample size.
 * @details The next formula is used:
 *
 * \f[
 * m = \sqrt[3]{4n\lambda}
 * \f]
 */ 
static unsigned long bspace_calc_len(const BSpaceNDOptions *opts)
{
    const unsigned int nbits_total = opts->ndims * opts->nbits_per_dim;
    const double log2_lambda = sr_log2(opts->lambda);
    return (unsigned long) pow(2.0, (nbits_total + 2.0 + log2_lambda) / 3.0);
}

/**
 * @brief Calculates \f$\lambda\f$ for the given sample length and number
 * of bits in its each value.
 * @details The next formula is used:
 *
 * \f[
 * \lambda = \frac{m^3}{4n}
 * \f]
 *
 * where \f$m\f$ is the sample size (values), \f$ n \f$ is the number of
 * bits in each sample.
 */
static double bspace_calc_lambda(const BSpaceNDOptions *opts, size_t len)
{
    const unsigned int nbits_total = opts->ndims * opts->nbits_per_dim;
    return pow((double) len, 3.0) / (4.0 * pow(2.0, nbits_total));
}


/**
 * @brief Calculates \f$\lambda\f$ for the given sample length and number
 * of bits in its each value.
 * @details The next formula is used:
 *
 * \f[
 * \lambda = \frac{m(m-1)(m-2)}{4n}
 * \f]
 *
 * where \f$m\f$ is the sample size (values), \f$ n \f$ is the number of
 * bits in each sample.
 */
static double bspace_calc_lambda_corrected(const BSpaceNDOptions *opts, size_t len)
{
    const unsigned int nbits_total = opts->ndims * opts->nbits_per_dim;
    const double dl = (double) len;
    return dl * (dl - 1.0) * (dl - 2.0) / (4.0 * pow(2.0, nbits_total));
}


typedef struct {
    size_t nbins;
    unsigned long long *eqcmp_freq;
    unsigned long long *npairs_freq;
    unsigned long long eqcmp_outliers;
    unsigned long long npairs_outliers;
    unsigned long long npoints;
} BSpaceHistogram;


static void BSpaceHistogram_init(BSpaceHistogram *obj, const BSpaceNDOptions *opts)
{
    const double var = sqrt(opts->lambda);
    double nbins = opts->lambda;
    while (sr_poisson_pvalue(nbins, opts->lambda) > 1e-20) {
        nbins += var;
    }
    obj->nbins = (size_t) nbins;
    obj->eqcmp_freq = calloc(obj->nbins, sizeof(unsigned long long));
    obj->npairs_freq = calloc(obj->nbins, sizeof(unsigned long long));
    obj->eqcmp_outliers = 0;
    obj->npairs_outliers = 0;
}


inline void BSpaceHistogram_add(BSpaceHistogram *obj, const BSpaceNPairs *elem)
{
    if (elem->eqcmp < obj->nbins) {
        obj->eqcmp_freq[elem->eqcmp]++;
    } else {
        obj->eqcmp_outliers++;
    }

    if (elem->npairs < obj->nbins) {
        obj->npairs_freq[elem->npairs]++;
    } else {
        obj->npairs_outliers++;
    }

    obj->npoints++;
}


static void BSpaceHistogram_dealloc(BSpaceHistogram *obj)
{
    free(obj->eqcmp_freq);
    free(obj->npairs_freq);
}


static size_t find_nbins_Oi_bound(const unsigned long long *freq, size_t nbins,
    unsigned long long Oi_min)
{
    size_t bnd = nbins;
    unsigned long long Oi_sum = 0;
    for (size_t i = nbins; i-- != 0;) {
        Oi_sum += freq[i];
        if (Oi_sum >= Oi_min) {
            return i;
        }
    }
    return bnd;
}


void BSpaceHistogramMetrics_init(BSpaceHistogramMetrics *obj,
    const unsigned long long *freq, size_t nbins, double lambda)
{
    const unsigned long long Oi_min = 10;
    obj->tvd_total = 0.0;
    obj->tvd_tail = 0.0;
    obj->chi2emp = 0.0;
    obj->chi2emp_df = 0;
    unsigned long long nsamples = 0;
    for (size_t i = 0; i < nbins; i++) {
        nsamples += freq[i];
    }
    unsigned long long Oi_cur = 0;
    double pi_cur = 0.0;
    const size_t nbins_Oi_bound = find_nbins_Oi_bound(freq, nbins, Oi_min);

    for (size_t i = 0; i < nbins; i++) {
        const double p_obs = (double) freq[i] / (double) nsamples;
        const double p_calc = sr_poisson_pdf((double) i, lambda);
        const double dp = fabs(p_obs - p_calc);
        if (freq[i] != 0) {
            obj->tvd_total += dp;
            obj->tvd_tail += p_calc;
            Oi_cur += freq[i];
            pi_cur += p_calc;
            if (Oi_cur >= Oi_min && (i < nbins_Oi_bound)) {
                obj->chi2emp += calc_chi2emp_term(Oi_cur, pi_cur * (double) nsamples);
                obj->chi2emp_df++;
                Oi_cur = 0;
                pi_cur = 0.0;
            }
        }
    }
    if (Oi_cur > 0) {
        obj->chi2emp += calc_chi2emp_term(Oi_cur, pi_cur * (double) nsamples);
        obj->chi2emp_df++;
    }    
    obj->tvd_total = 0.5 * obj->tvd_total;    
    obj->tvd_tail = 0.5 * (1.0 - obj->tvd_tail);
    if (obj->tvd_tail < 0) obj->tvd_tail = 0;
    obj->tvd_total += obj->tvd_tail;
    if (obj->tvd_total > 1) obj->tvd_total = 1;
    if (obj->chi2emp_df > 1) {
        obj->chi2emp_df--;
        obj->chi2emp_pvalue = sr_chi2_pvalue(obj->chi2emp, obj->chi2emp_df);
    } else {
        obj->chi2emp_pvalue = NAN;
    }
}


static void BSpaceHistogramMetrics_print_line(const BSpaceHistogramMetrics *obj,
    const char *name, const CallerAPI *intf)
{
    intf->printf("    %12s %12g %12g %12g %5lu %12g\n",
        name, obj->tvd_total, obj->tvd_tail, obj->chi2emp,
        obj->chi2emp_df, obj->chi2emp_pvalue);
}


void BSpaceStats_print(const BSpaceStats *obj, const CallerAPI *intf)
{
    intf->printf("  x(DIEHARD/eqcmp) = %llu; p = %g; 1-p = %g\n",
        obj->total.eqcmp, obj->total_p.eqcmp, obj->total_cdf.eqcmp);
    intf->printf("    DIEHARD/eqcmp corr.L: p = %g; 1-p = %g\n",
        obj->total_p.eqcmp_corr, obj->total_cdf.eqcmp_corr);
    intf->printf("  x(KL2002/npairs) = %llu; p = %g; 1-p = %g\n",
        obj->total.npairs, obj->total_p.npairs, obj->total_cdf.npairs);
    if (obj->is_hm_valid) {
        intf->printf("  Extended statistics for asymptotic behaviour verification\n");
        intf->printf("    %12s %12s %12s %12s %5s %12s\n",
            "", "tvd_total", "tvd_tail", "chi2emp", "df", "chi2_p");
        BSpaceHistogramMetrics_print_line(&obj->eqcmp,      "eqcmp",      intf);
        BSpaceHistogramMetrics_print_line(&obj->eqcmp_corr, "eqcmp_corr", intf);
        BSpaceHistogramMetrics_print_line(&obj->npairs,     "npairs",     intf);
    }
}


/**
 * @brief 32/64-bit versions of n-dimensional birthday spacings test.
 */
#define BSPACE_ND_TEST_FUNC_TPL(suffix, type) \
BSpaceStats bspace##suffix##_nd_test(GeneratorState *obj, const BSpaceNDOptions *opts) \
{ \
    const size_t len = bspace_calc_len(opts); \
    type *u = calloc(len, sizeof(type)); \
    ASSERT_MALLOC_PTR(u, "bspace_nd_test") \
    BSpaceStats res; \
    res.total.eqcmp = 0; res.total.npairs = 0; \
    res.lambda = bspace_calc_lambda(opts, len); \
    res.lambda_corr = bspace_calc_lambda_corrected(opts, len); \
    res.is_hm_valid = (opts->nsamples >= 100) ? 1 : 0; \
    if (res.is_hm_valid) { /* Extended statistics */ \
        BSpaceHistogram hist; \
        BSpaceHistogram_init(&hist, opts); \
        for (size_t i = 0; i < opts->nsamples; i++) { \
            bspace_make_tuples##suffix(opts, obj->gi, obj->state, u, len); \
            const BSpaceNPairs npairs_i = bspace_get_npairs##suffix(u, len); \
            BSpaceNPairs_add(&res.total, &npairs_i); \
            BSpaceHistogram_add(&hist, &npairs_i); \
        } \
        BSpaceHistogramMetrics_init(&res.eqcmp,      hist.eqcmp_freq,  hist.nbins, res.lambda); \
        BSpaceHistogramMetrics_init(&res.eqcmp_corr, hist.eqcmp_freq,  hist.nbins, res.lambda_corr); \
        BSpaceHistogramMetrics_init(&res.npairs,     hist.npairs_freq, hist.nbins, res.lambda_corr); \
        BSpaceHistogram_dealloc(&hist); \
    } else { /* Only basic statistics */ \
        for (size_t i = 0; i < opts->nsamples; i++) { \
            bspace_make_tuples##suffix(opts, obj->gi, obj->state, u, len); \
            const BSpaceNPairs npairs_i = bspace_get_npairs##suffix(u, len); \
            BSpaceNPairs_add(&res.total, &npairs_i); \
        } \
    } \
    const double nlambda      = res.lambda * (double) opts->nsamples; \
    const double nlambda_corr = res.lambda_corr * (double) opts->nsamples; \
    const double eqcmp        = (double) res.total.eqcmp; \
    const double npairs       = (double) res.total.npairs; \
    res.total_p.eqcmp         = sr_poisson_pvalue(eqcmp, nlambda); \
    res.total_cdf.eqcmp       = sr_poisson_cdf(eqcmp, nlambda); \
    res.total_p.eqcmp_corr    = sr_poisson_pvalue(eqcmp, nlambda_corr); \
    res.total_cdf.eqcmp_corr  = sr_poisson_cdf(eqcmp, nlambda_corr); \
    res.total_p.npairs        = sr_poisson_pvalue(npairs, nlambda_corr); \
    res.total_cdf.npairs      = sr_poisson_cdf(npairs, nlambda_corr); \
    free(u); \
    return res; \
}

BSPACE_ND_TEST_FUNC_TPL(32, uint32_t)
BSPACE_ND_TEST_FUNC_TPL(64, uint64_t)


/**
 * @brief n-dimensional birthday spacings test.
 * @details An implementation of classical N-dimensional birthday spacings test
 * suggested by G. Marsaglia. The number of duplicates in spacings obeys
 * Poisson distribution with the next mathematical expectance:
 *
 * \f[
 * \lambda = \frac{n^3}{4m}
 * \f]
 *
 * where \f$n\f$ is the number of points in the sample and \f$m\f$ is the
 * number of "birthdays" (number of possible values per point, if each point
 * is encoded by \f$ k \f$ bits - then \f$ m = 2^k \f$.
 *
 * The \f$n\f$ value is automatically selected to provide \f$ \lambda = 4\f$,
 * an optimal parameter for Poisson distribution.
 *
 * In the case of 1-dimensional test one point is made from 1 pseudorandom
 * value, in the case of N-dimensional test -- from lower or higher bits of 
 * N points. These tuples are NOT OVERLAPPING!
 *
 * It also has a special mode for one-dimensional 64-bit birthday spacings.
 * In the case of 32-bit PRNG it automatically switches to the 2D 32-bit
 * birthday spacings test.
 *
 * References:
 *
 * 1. Marsaglia G., Tsang W. W. Some Difficult-to-pass Tests of Randomness
 *    // Journal of Statistical Software. 2002. V. 7. N. 3. P.1-9.
 *    https://doi.org/10.18637/jss.v007.i03
 * 2. Klykova N. V. Limit Distribution of a Number of Coinciding Intervals
 *    // Theory of Probability & Its Applications. 2003. V. 47. N 1
 *    P. 151-156. https://doi.org/10.1137/S0040585X97979512
 * 3. Клыкова Н. В. Предельное распределение числа совпадающих промежутков
 *    // Теория вероятн. и ее примен. 2002. Т. 47. N 1. С.147-152.
 *    https://doi.org/10.4213/tvp3069
 * 4. Kruglov V. I. Limit distributions of the number of vectors satisfying
 *    a linear relation // Discrete Mathematics and Applications. 2008. V. 18.
 *    N 5. P. 465-481. https://doi.org/10.1515/DMA.2008.034
 * 5. Круглов В. И. Предельные распределения числа наборов, удовлетворяющих
 *    линейному соотношению // Дискрет. матем. 2008. Т. 20. N 4. С. 120-135
 *    https://doi.org/10.4213/dm1032
 * 6. L'Ecuyer P, Simard R. On the performance of birthday spacings tests
 *    with certain families of random number generators // Mathematics and
 *    Computers in Simulation. 2001. V. 55. N 1. P. 131-137.
 *    https://doi.org/10.1016/S0378-4754(00)00253-6
 * 7. https://github.com/alvoskov/SmokeRand/issues/34
 */
TestResults bspace_nd_test(GeneratorState *obj, const BSpaceNDOptions *opts)
{
    TestResults ans = TestResults_create("bspace_nd");
    if (opts->ndims * opts->nbits_per_dim > 64 ||
        (obj->gi->nbits != 32 && obj->gi->nbits != 64)) {
        obj->intf->printf("Birthday spacings test error:\n");
        obj->intf->printf("  invalid ndims or nbits_per_dim values\n");
        return ans;
    }
    if (opts->lambda < 1 || opts->lambda > 1024) {
        obj->intf->printf("Birthday spacings test error:\n");
        obj->intf->printf("  lambda must be between 1 and 1024\n");
        return ans;
    }
    // A special case: 64-bit one-dimensional test for 32-bit
    // generator.
    if (opts->nbits_per_dim == 64 && opts->ndims == 1 &&
        obj->gi->nbits == 32) {
        BSpaceNDOptions opts32;
        opts32.nbits_per_dim = 32;
        opts32.ndims = 2;
        opts32.nsamples = opts->nsamples;
        opts32.get_lower = opts->get_lower;
        opts32.lambda = opts->lambda;
        obj->intf->printf("Birthday spacings test: 1D 64-bit test for 32-bit PRNG\n");
        obj->intf->printf("Switching to the 2D 32-bit test\n");
        return bspace_nd_test(obj, &opts32);
    }
    // Initialize some variables
    unsigned long len = bspace_calc_len(opts);
    const double lambda = bspace_calc_lambda(opts, len);
    const double lambda_corr = bspace_calc_lambda_corrected(opts, len);
    // Show information about the test
    obj->intf->printf("Birthday spacings test\n");
    obj->intf->printf("  ndims = %u; nbits_per_dim = %u; get_lower = %d; all_pairs = %d\n",
        opts->ndims, opts->nbits_per_dim, opts->get_lower, opts->all_pairs);
    obj->intf->printf("  nsamples = %lu; len = %lu, lambda = %g, lambda_corr = %g\n",
        opts->nsamples, len, lambda, lambda_corr);
    // Compute number of duplicates
    const unsigned int nbits_total = opts->ndims * opts->nbits_per_dim;
    const BSpaceStats stats = (nbits_total > 32) ?
        bspace64_nd_test(obj, opts) : bspace32_nd_test(obj, opts);
    BSpaceStats_print(&stats, obj->intf);
    ans.penalty = PENALTY_BSPACE;
    // Calculate the output statistics
    if (opts->all_pairs) {
        // Klykova-2002 statistics
        obj->intf->printf("  x(KL2002) and lambda_corr will be used\n");
        ans.x = (double) stats.total.npairs;
        ans.p = stats.total_p.npairs;
        ans.alpha = stats.total_cdf.npairs;
    } else {
        // DIEHARD statistics
        obj->intf->printf("  x(DIEHARD) and lambda will be used\n");
        ans.x = (double) stats.total.eqcmp;
        ans.p = stats.total_p.eqcmp;
        ans.alpha = stats.total_cdf.eqcmp;
    }
    obj->intf->printf("  x = %.0f; p = %g; 1-p = %g\n", ans.x, ans.p, ans.alpha);
    obj->intf->printf("\n");
    return ans;
}

/**
 * @brief Calculate p-value for the birthday spacings test with decimation
 * and write it to the output buffer if it is smaller than the p-value
 * that is already written in it.
 */
static void bspace4_8d_decimated_pvalue(TestResults *ans, const char *name,
    uint32_t *u, size_t len, double lambda, const CallerAPI *intf)
{
    const BSpaceNPairs stats = bspace_get_npairs32(u, len);
    const double x = (double) stats.eqcmp; /// TODO: control!
    const double p = sr_poisson_pvalue(x, lambda);
    const double alpha = sr_poisson_cdf(x, lambda);
    intf->printf("  %-30s x = %6.0f; p = %g\n", name, x, p);
    if (p < ans->p) {
        ans->p = p;
        ans->x = x;
        ans->alpha = alpha;
    }
}


/**
 * @brief A specialized version of birthday spacings test designed for
 * detection of truncated 128-bit and 96-bit LCGs with modulo \f$ 2^k \f$.
 * @details It is a modification of 8-dimensional 8-bit (lower bits) birthday
 * spacings test. But only every 1 of `step` values are used for construction
 * of tuples. The `step` value should be power of 2. Such decimation reduces
 * an effective period of LCG and allows to detect anomalies in 96-bit
 * and 128-bit LCGs with module \f$ 2^{96} \f$ or \f$ 2^{128} \f$. Not
 * sensitive to LCGs with prime modulus.
 *
 * An idea of the test was partially inspired by the TMFn test from
 * PractRand 0.94 test suite by Chris Doty-Humphrey. The TMFn test also uses
 * decimation and takes only 1 or 2 64-bit values at the beginning of blocks
 * consisting of 4096 bytes. But they are analyzed by some mysterous bitwise
 * operations and g-test, not by means of birthday spacings.
 *
 * Sensitivity of 64-bit version of decimated birthday spacings test
 * for different steps:
 *
 * - 256 is enough to detect 128-bit LCG with truncation of lower 64 bits
 * - 8192 is enough to detect the same PRNG with truncation of lower 96 bits.
 *
 * Sensitivity of 32-bit version for different steps:
 *
 * - \f$2^{6}\f$ (64): detects 64-bit LCG with truncation of lower 32 bits.
 * - \f$2^{12}\f$ (4096): detects 128-bit LCG with truncation of lower 64 bits.
 * - \f$2^{18}\f$ (262144) detects 128-bit LCG with truncation of lower 96 bits.
 * - \f$2^{24}\f$: upper 8 bits from 128-bit LCG are detected as not random.
 *
 * But 64-bit version (8_8d) requires 6658042 points instead of 4096, i.e.
 * 1626 times more. And transition to 32-bit version gives about 20x
 * performance boost and allows to detect 128-bit LCGs even in fast batteries.
 *
 * 32-bit decimated birthday spacings test is much more sensitive than TMFn
 * from PractRand: it requires 1 GiB to detect 128-bit LCG with truncated 64 bits
 * (PractRand needs 128 GiB) and 32 GiB to detect 128-bit LCG with truncated 96 bits
 * (PractRand doesn't detect it at 32 TiB sample).
 *
 * @param obj   Analyzed generator and its state.
 * @param step  Decimation step: only 1 of `step` values will be used by the
 *              test. 4096 is enough to detect 128-bit LCG with truncation of
 *              lower 64 bits, 262144 is enough to detect the same PRNG with
 *              truncation of lower 96 bits.
 */
TestResults bspace4_8d_decimated_test(GeneratorState *obj, unsigned long step)
{
    const BSpaceNDOptions opts =
        {.lambda = 4, .nbits_per_dim = 4, .ndims = 8, .nsamples = 1, .get_lower = 1};
    TestResults ans = TestResults_create("bspace4_8d_dec");
    //const unsigned int nbits_total = 32;
    const size_t len = bspace_calc_len(&opts);
    const double lambda = bspace_calc_lambda(&opts, len);
    // Show information about the test
    obj->intf->printf("Birthday spacings test with decimation\n");
    obj->intf->printf("  ndims = 8; nbits_per_dim = 4; step = %lu\n", step);
    obj->intf->printf("  nsamples = 1; len = %lld, lambda = %g\n",
        (unsigned long long) len, lambda);
    // Run the test
    uint32_t *u = calloc(len, sizeof(uint32_t));
    uint32_t *u_high_rev = calloc(len, sizeof(uint32_t));
    uint32_t *u_high_norev = calloc(len, sizeof(uint32_t));
    if (u == NULL || u_high_rev == NULL || u_high_norev == NULL) {
        fprintf(stderr, "***** bspace4_8d_decimated: not enough memory *****\n");
        free(u); free(u_high_rev); free(u_high_norev);
        exit(EXIT_FAILURE);
    }

    for (size_t i = 0; i < len; i++) {
        for (int j = 0; j < 8; j++) {
            const uint64_t x = obj->gi->get_bits(obj->state);
            const uint32_t x_hi4 = (uint32_t) (x >> (obj->gi->nbits - 4));
            // Take lower 4 bits
            u[i] <<= 4;
            u[i] |=  (uint32_t) (x & 0xF);
            // Take higher 4 bits with reversal
            u_high_rev[i] <<= 4;
            u_high_rev[i] |= reverse_bits4((uint8_t) x_hi4);
            // Take higher 4 bits without reversal
            u_high_norev[i] <<= 4;
            u_high_norev[i] |= x_hi4;
            // Decimation
            for (unsigned long k = 0; k < step - 1; k++) {
                (void) obj->gi->get_bits(obj->state);
            }
        }
    }
    ans.penalty = PENALTY_BSPACE_DEC;
    ans.p = 1000.0;
    bspace4_8d_decimated_pvalue(&ans, "Lower bits:", u, len, lambda, obj->intf);
    bspace4_8d_decimated_pvalue(&ans, "Higher bits (reversed):",
        u_high_rev, len, lambda, obj->intf);
    bspace4_8d_decimated_pvalue(&ans, "Higher bits (no reverse):",
        u_high_norev, len, lambda, obj->intf);
    TestResults_set_pmin_ntests(&ans, 3, ans.p);
    obj->intf->printf("  %-30s x = %6.0f; p = %g\n",
        "Final result:", ans.x, ans.p);
    obj->intf->printf("\n");
    free(u);
    free(u_high_rev);
    free(u_high_norev);
    return ans;
}

/////////////////////////////////////////////
///// CollisionOver test implementation /////
/////////////////////////////////////////////

/**
 * @brief Make overlapping tuples (points in n-dimensional space) for
 * collisionover test. It may use either higher or lower bits.
 */
static inline void collisionover_make_tuples(const CollOverNDOptions *opts,
    const GeneratorInfo *gi, void *state, uint64_t *u, size_t len)
{
    uint64_t cur_tuple = 0;
    const unsigned int rshift = (opts->ndims - 1) * opts->nbits_per_dim;
    if (opts->get_lower) {
        // Take lower bits
        uint64_t mask;
        if (opts->nbits_per_dim == 64) {
            mask = 0xFFFFFFFFFFFFFFFF;
        } else {
            mask = (1ull << opts->nbits_per_dim) - 1ull;
        }
        // Initialize the first tuple
        for (int j = 0; j < 8; j++) {
            cur_tuple >>= opts->nbits_per_dim;
            cur_tuple |= (gi->get_bits(state) & mask) << rshift;
        }
        // Generate other tuples
        for (size_t i = 0; i < len; i++) {
            cur_tuple >>= opts->nbits_per_dim;
            cur_tuple |= (gi->get_bits(state) & mask) << rshift;
            u[i] = cur_tuple;
        }
    } else {
        // Take higher bits
        unsigned int shr = gi->nbits - opts->nbits_per_dim;
        // Initialize the first tuple
        for (int j = 0; j < 8; j++) {
            cur_tuple >>= opts->nbits_per_dim;
            cur_tuple |= (gi->get_bits(state) >> shr) << rshift;
        }
        // Generate other tuples
        for (size_t i = 0; i < len; i++) {
            cur_tuple >>= opts->nbits_per_dim;
            cur_tuple |= (gi->get_bits(state) >> shr) << rshift;
            u[i] = cur_tuple;
        }
    }
}


/**
 * @brief "CollisionOver" modification of "Monkey test". The algorithm was
 * suggested by developers of TestU01.
 * @details Number of collision obeys the Poisson distribution with the next
 * mathematical expectance:
 *
 * \f[
 * \mu = d^t \left(\lambda - 1 + e^{-\lambda} \right)
 * \f]
 *
 * where \f$d\f$ is number of states per dimensions, \f$t\f$ is the number
 * of dimensions and \f$\lambda\f$ is so-called "density":
 *
 * \f[
 * \lambda = \frac{n - t + 1}{d^t}
 * \f]
 *
 * where \f$n\f$ is the number of points in the sample. The formula are correct
 * only when \f$ n \ll d^t \f$.
 *
 * The formula are taken from the TestU01 user manual.
 */
TestResults collisionover_test(GeneratorState *obj, const CollOverNDOptions *opts)
{
    const size_t n = opts->n;
    uint64_t *u = calloc(n, sizeof(uint64_t));
    ASSERT_MALLOC_PTR(u, "collisionover_test")
    const uint64_t nstates_u64 = 1ull << opts->ndims * opts->nbits_per_dim;
    uint64_t Oi[4] = {0, 0, 0, 0};
    Oi[0] = nstates_u64;
    const double nstates = (double) nstates_u64;
    const double lambda = ((double) n - (double) opts->ndims + 1.0) / nstates;
    const double mu = nstates * (lambda - 1 + exp(-lambda));
    TestResults ans;
    ans.name = "CollisionOver";
    obj->intf->printf("CollisionOver test\n");
    obj->intf->printf("  ndims = %d; nbits_per_dim = %d; n = %lu, get_lower = %d\n",
        opts->ndims, opts->nbits_per_dim, opts->n, opts->get_lower);
    obj->intf->printf("  nsamples = %lu; len = %lu, mu = %g * %d\n",
        opts->nsamples, n, mu, (int) opts->nsamples);

    ans.penalty = PENALTY_COLLOVER;
    ans.x = 0;
    for (unsigned long i = 0; i < opts->nsamples; i++) {
        collisionover_make_tuples(opts, obj->gi, obj->state, u, n);
        // Find collisions by sorting the array
        fastsort64(u, n);
        size_t ncopies = 0;
        for (size_t j = 0; j < n - 1; j++) {
            if (u[j] == u[j + 1]) {
                ncopies++;
            } else {
                Oi[(ncopies < 3) ? (ncopies + 1) : 3]++;
                Oi[0]--;
                ncopies = 0;
            }
        }
    }
    ans.x += (double) Oi[2];
    ans.p = sr_poisson_pvalue(ans.x, mu * (double) opts->nsamples);
    ans.alpha = sr_poisson_cdf(ans.x, mu * (double) opts->nsamples);
    // Frequency table
    double Ei = exp(-lambda) * nstates;
    obj->intf->printf("  Frequencies table (average per sample)\n");
    obj->intf->printf(" -----------------------------------------\n");
    obj->intf->printf("  %5s %16s %16s\n", "Freq", "Oi", "Ei");
    for (int i = 0; i < 4; i++) {
        const uint64_t Oi_normed = (i == 0) ? Oi[i] : Oi[i] / opts->nsamples;
        obj->intf->printf("  %5d %16lld %16.1f\n", i, Oi_normed, Ei);
        Ei *= lambda / (i + 1.0);
    }
    obj->intf->printf(" -----------------------------------------\n");
    // Calculate statistics for p-value
    obj->intf->printf("  lambda = %g, mu = %g * %d\n",
        lambda, mu, (int) opts->nsamples);
    obj->intf->printf("  x = %g; p = %g\n", ans.x, ans.p);
    obj->intf->printf("\n");
    free(u);
    return ans;
}

///////////////////////////////////
///// Gap test implementation /////
///////////////////////////////////

/**
 * @brief Calculates the maximal gap length for the given probability (failure threshold)
 * @param opts       Gap test settings.
 * @param pgap_fail  p-value for failure threshold.
 * @return Maximal gap length.
 */
static unsigned long long GapOptions_max_gaplen(const GapOptions *opts, double pgap_fail)
{
    const double p = 1.0 / (double) (1ull << opts->shl); // beta in the floating point format
    return (unsigned long long) ((log(pgap_fail) - log(p)) / log(1.0 - p));
}


typedef struct {
    // Frequency table
    size_t *Oi;
    size_t nbins;
    // Test settings
    uint64_t mask;
    double beta;
    // Current state
    size_t gap_len; ///< Length of the current gap
    unsigned long long ngaps; ///< Number of processed gaps
} GapFreqTable;


typedef struct {
    double chi2;            ///< chi2 statistics.
    double zabs_sum;        ///< `|z|` statistics obtained from `chi2`.
    double zabs_maxbin_raw; ///< `|z|` maximal value for `|Oi - Ei| / Ei**0.5`.
    double zabs_maxbin;     ///< `|z|` renormed for multiple comparison.
    size_t ind_maxbin;
    double pvalue_sum;
    double pvalue_maxbin;
} GapTestStats;


void GapFreqTable_init(GapFreqTable *obj, uint64_t mask, size_t nbins, double beta)
{
    obj->Oi = calloc(nbins + 1, sizeof(size_t));
    obj->nbins = nbins;
    obj->mask = mask;
    obj->beta = beta;
    obj->gap_len = 0;
    obj->ngaps = 0;
    ASSERT_MALLOC_PTR(obj->Oi, "GapFreqTable_init")
}

static inline void GapFreqTable_add_value(GapFreqTable *obj, uint64_t u)
{
    if ((u & obj->mask) == 0) {
        obj->Oi[(obj->gap_len < obj->nbins) ? obj->gap_len : obj->nbins]++;
        obj->gap_len = 0;
        obj->ngaps++;
    } else {
        obj->gap_len++;
    }
}

GapTestStats GapFreqTable_calc_stats(GapFreqTable *obj)
{
    const double p = obj->beta, ngaps = (double) obj->ngaps;
    GapTestStats ans = {.chi2 = 0.0, .zabs_sum = 0.0,
        .zabs_maxbin_raw = 0.0, .zabs_maxbin = 0.0, .ind_maxbin = 0};
    // Calculate chi2 and zabs_maxbin_raw
    for (size_t i = 0; i < obj->nbins; i++) {
        const double Ei = p * pow(1.0 - p, (double) i) * ngaps;
        const double t = calc_chi2emp_term(obj->Oi[i], Ei);
        const double sqrt_t = sqrt(t);
        if (ans.zabs_maxbin_raw < sqrt_t) {
            ans.zabs_maxbin_raw = sqrt_t;
            ans.ind_maxbin = i;
        }
        ans.chi2 += t;
    }
    // Calculate some other statistics and p-values
    // a) chi2emp to zabs
    const unsigned long f = (unsigned long) (obj->nbins - 1);
    ans.zabs_sum = fabs(sr_chi2_to_stdnorm_approx(ans.chi2, f));
    ans.pvalue_sum = sr_halfnormal_pvalue(ans.zabs_sum);
    // b) renorm ans.zabs_maxbin_raw
    ans.pvalue_maxbin = sr_geom_cdf(
        (unsigned long) obj->nbins,
        sr_halfnormal_pvalue(ans.zabs_maxbin_raw)
    );
    ans.zabs_maxbin = (ans.pvalue_maxbin > DBL_MIN) ?
        -sr_stdnorm_inv(0.5 * ans.pvalue_maxbin) : 40.0;
    return ans;
}


void GapTestStats_print(const GapTestStats *obj, const char *prefix, const CallerAPI *intf)
{
    intf->printf("  %6s\n", prefix);
    intf->printf("    sum:    zabs = %g; p = %g; chi2 = %g\n",
        obj->zabs_sum, obj->pvalue_sum, obj->chi2);
    intf->printf("    maxbin: zabs = %g; p = %g; ind = %lu; zabs_raw = %g\n",
        obj->zabs_maxbin, obj->pvalue_maxbin,
        (unsigned long) obj->ind_maxbin, obj->zabs_maxbin_raw);
}


void GapFreqTable_destruct(GapFreqTable *obj)
{
    free(obj->Oi);
    obj->Oi = NULL;
}


/**
 * @brief Knuth's gap test for detecting lagged Fibonacci generators.
 * @details Gap is \f$ [0;\beta) \f$ where \f$\beta = 1 / (2^{shl}) \f$.
 * It contains two subtests: (1) for the raw values; (2) for the reverse
 * bits order. For each subtests two statistics are calculated:
 *
 * 1. `chi2emp`: \f$ \sum_i \frac{\left(O_i - E_i\right)^2}{E_i} \f$.
 * 2. `zabs_maxbin_raw`: \f$ \max_i \frac{|O_i - E_i|}{\sqrt{E_i}} \f$, allows
 *    to find gaps with anomalies.
 */
TestResults gap_test(GeneratorState *obj, const GapOptions *opts)
{
    const double pgap_fail = 1.0e-15, Ei_min = 10.0;
    const double p = 1.0 / (double) (1ull << opts->shl); // beta in the floating point format
    const uint64_t beta_mask_lo = (1ULL << opts->shl) - 1;
    const uint64_t beta_mask_hi = beta_mask_lo << (obj->gi->nbits - opts->shl);
    const unsigned long long ngaps = opts->ngaps;
    TestResults ans = TestResults_create("Gap");
    const double nbins_dbl = log(Ei_min / ((double) ngaps * p)) / log(1 - p);
    if (nbins_dbl < 10.0) {
        obj->intf->printf("  Number of gaps is too small\n");
        ans.p = NAN;
        ans.alpha = NAN;
        ans.x = NAN;
        return ans;
    }
    const size_t nbins = (size_t) nbins_dbl;
    GapFreqTable gaps_hi, gaps_lo;
    GapFreqTable_init(&gaps_hi, beta_mask_hi, nbins, p);
    GapFreqTable_init(&gaps_lo, beta_mask_lo, nbins, p);
    const unsigned long long max_gap_len = GapOptions_max_gaplen(opts, pgap_fail);
    obj->intf->printf("Gap test\n");
    obj->intf->printf("  alpha = 0.0; beta = %g; shl = %u;\n", p, opts->shl);
    obj->intf->printf("  ngaps = %llu (2^%.2f or 10^%.2f); nbins = %llu\n",
        ngaps, sr_log2((double) ngaps), log10((double) ngaps),
        (unsigned long long) nbins);
    obj->intf->printf("  max_gap_len = %llu\n", max_gap_len);

    unsigned long long nvalues = 0;
    do {
        uint64_t u = obj->gi->get_bits(obj->state); nvalues++;
        GapFreqTable_add_value(&gaps_hi, u);
        GapFreqTable_add_value(&gaps_lo, u);
        if (gaps_hi.gap_len >= max_gap_len || gaps_lo.gap_len >= max_gap_len) {
            obj->intf->printf("  Generator output doesn't hit the gap! p <= %g\n", pgap_fail);
            ans.p = pgap_fail;
            ans.alpha = 1.0 - ans.p;
            ans.x = NAN;
            GapFreqTable_destruct(&gaps_hi);
            GapFreqTable_destruct(&gaps_lo);            
            return ans;
        }
    } while (gaps_hi.ngaps < ngaps || gaps_lo.ngaps < ngaps);

    const GapTestStats stats_hi = GapFreqTable_calc_stats(&gaps_hi);
    const GapTestStats stats_lo = GapFreqTable_calc_stats(&gaps_lo);
    GapFreqTable_destruct(&gaps_hi);
    GapFreqTable_destruct(&gaps_lo);

    ans.penalty = PENALTY_GAP;
    ans.x = stats_hi.zabs_sum; ans.p = stats_hi.pvalue_sum;
    if (stats_hi.zabs_maxbin > ans.x) { ans.x = stats_hi.zabs_maxbin; ans.p = stats_hi.pvalue_maxbin; }
    if (stats_lo.zabs_maxbin > ans.x) { ans.x = stats_lo.zabs_maxbin; ans.p = stats_lo.pvalue_maxbin; }
    if (stats_lo.zabs_sum    > ans.x) { ans.x = stats_lo.zabs_sum;    ans.p = stats_lo.pvalue_sum; }
    TestResults_set_pmin_ntests(&ans, 4, ans.p);
    obj->intf->printf("  Values processed: %llu (2^%.1f)\n",
        nvalues, sr_log2((double) nvalues));
    GapTestStats_print(&stats_hi, "High: ", obj->intf);
    GapTestStats_print(&stats_lo, "Low:  ", obj->intf);
    obj->intf->printf("  Total:\n");
    obj->intf->printf("    zabs = %g; p = %g\n", ans.x, ans.p);
    obj->intf->printf("\n");
    return ans;
}

///////////////////////////////////////////////
///// Gap16 ('rda16') test implementation /////
///////////////////////////////////////////////


typedef struct {
    unsigned long long ngaps_total;
    unsigned long long ngaps_with0;
    double p_total;
    double p_with0;
} GapFrequency;

typedef struct {
    GapFrequency *f; ///< Frequency array
    size_t nbins;
} GapFrequencyArray;

/**
 * @brief Create array of gaps frequencies and theoretical probabilities.
 * @param nbins Number of bins (bin 0 for gap with length 0, bin 1 for gap
 * with length 1 etc.)
 * @param p Probability of number to be inside interval (e.g. for 16-bit word
 * to be equal to 0).
 */
static GapFrequencyArray *GapFrequencyArray_create(size_t nbins, double p)
{
    GapFrequencyArray *gapfreq = calloc(1, sizeof(GapFrequencyArray));
    ASSERT_MALLOC_PTR(gapfreq, "gap16_count0")
    gapfreq->f = calloc(nbins + 1, sizeof(GapFrequency));
    if (gapfreq->f == NULL) {
        fprintf(stderr, "***** gap16_count0: not enough memory (nbins = %llu) *****\n",
            (unsigned long long) nbins);
        exit(EXIT_FAILURE);
    }
    gapfreq->nbins = nbins;
    double p_gap = p;
    for (size_t i = 0; i < nbins; i++) {
        gapfreq->f[i].p_total = p_gap;
        p_gap *= 1.0 - p;
        if (i > 1) {
            gapfreq->f[i].p_with0 = 1.0 - sr_binomial_pdf(0, (unsigned long) i, p);
        } else if (i == 1) {
            gapfreq->f[i].p_with0 = p;
        } else if (i == 0) {
            gapfreq->f[i].p_with0 = 0.0;
        }
    }
    return gapfreq;
}


static void
GapFrequencyArray_inc_total(GapFrequencyArray *obj, unsigned long long gap_len)
{
    if (gap_len < obj->nbins)
        obj->f[gap_len].ngaps_total++;
}


static void
GapFrequencyArray_inc_with0(GapFrequencyArray *obj, unsigned long long gap_len)
{
    if (gap_len < obj->nbins)
        obj->f[gap_len].ngaps_with0++;
}


static void GapFrequencyArray_free(GapFrequencyArray *obj)
{
    free(obj->f);
    obj->f = NULL;
    obj->nbins = 0;
    free(obj);
}

static double GapFrequency_calc_z_with0(const GapFrequency *gf)
{
    unsigned long ngaps_total = (unsigned long) gf->ngaps_total;
    unsigned long ngaps_with0 = (unsigned long) gf->ngaps_with0;
    double alpha = sr_binomial_cdf(ngaps_with0, ngaps_total, gf->p_with0);
    double pvalue = sr_binomial_pvalue((double) ngaps_with0, (double) ngaps_total, gf->p_with0);
    // Check if discretization error is big enough to take it into account
    // It can be e.g. rather sensitive in the case of binopdf(1085, 1085, 0.992085)
    // when mathematical expectance is 1076.4 and standard deviation is 2.91.
    // It means that 1085 will give p-value 1 but is still inside 4sigma
    if (pvalue < 1e-10 || alpha < 1e-10) {
        double p_discrete = sr_binomial_pdf(ngaps_with0, ngaps_total, gf->p_with0);
        if (p_discrete > 1e-10) {
            pvalue = p_discrete;
            alpha = 1 - pvalue;
        }
    }
    // Convert to normal distribution
    double z_w0 = (pvalue < 0.5) ? -sr_stdnorm_inv(pvalue) : sr_stdnorm_inv(alpha);
    if (z_w0 < -40.0) {
        z_w0 = -40.0;
    } else if (z_w0 > 40.0) {
        z_w0 = 40.0;
    }
    return z_w0;
}

/**
 * @brief Calculate the \f$\sum_i (O_i - E_i)^2 / E_i\f$ sum for chi-square
 * criterion and then convert it to the standard normal distribution.
 * @param obj Gaps frequency array.
 * @param ngaps Total (theoretical) number of gaps.
 */
static double GapFrequencyArray_sumsq_as_norm(const GapFrequencyArray *obj,
    unsigned long long ngaps)
{
    double chi2emp = 0.0;
    for (size_t i = 0; i < obj->nbins; i++) {
        unsigned long long Oi = obj->f[i].ngaps_total;
        double Ei = (double) ngaps * obj->f[i].p_total;
        chi2emp += calc_chi2emp_term(Oi, Ei);
    }
    return sr_chi2_to_stdnorm_approx(chi2emp, (unsigned long) (obj->nbins - 1));
}

void gap16_count0_mainloop(GapFrequencyArray *gapfreq, GapFrequencyArray *gapfreq_rb,
    GeneratorState *obj, unsigned long long ngaps)
{
    const unsigned int w16_per_num = obj->gi->nbits / 16;
    const unsigned long long mod_mask = w16_per_num - 1;
    const unsigned long long nbins = (unsigned long long) gapfreq->nbins;
    unsigned long long last0_pos = ULLONG_MAX;
    uint64_t u = 0;
    unsigned long long *lastw16_pos = calloc(65536, sizeof(unsigned long long));
    ASSERT_MALLOC_PTR(lastw16_pos, "gap16_count0")
    for (size_t i = 0; i < 65536; i++) {
        lastw16_pos[i] = ULLONG_MAX;
    }
    for (unsigned long long pos = 0; pos < ngaps; pos++) {
        // Generate 16-bit word
        if ((pos & mod_mask) == 0) {
            u = obj->gi->get_bits(obj->state);
        }
        uint64_t w16 = u & 0xFFFF;
        u >>= 16;
        // Update "last seen 0" position
        //if (w16 == 0) {
        //    last0_pos = pos;
        //}
        // Update gaps information (symmetric boundaries)
        if (lastw16_pos[w16] != ULLONG_MAX) {
            // a) Get beginning and length
            unsigned long long gap_len = pos - lastw16_pos[w16] - 1;
            if (gap_len >= nbins) gap_len = nbins;
            // b) Update frequency table
            if (last0_pos != ULLONG_MAX && last0_pos > lastw16_pos[w16]) {
                GapFrequencyArray_inc_with0(gapfreq, gap_len);
            }
            GapFrequencyArray_inc_total(gapfreq, gap_len);
        }
        // Update gaps information (asymmetric boundaries)
        if (last0_pos != ULLONG_MAX) {
            // a) Get beginning and length
            unsigned long long gap_len = pos - last0_pos - 1;
            if (gap_len >= nbins) gap_len = nbins;
            // b0 Update frequency table
            if (lastw16_pos[w16] != ULLONG_MAX && lastw16_pos[w16] > last0_pos) {
                GapFrequencyArray_inc_with0(gapfreq_rb, gap_len);
            }
            GapFrequencyArray_inc_total(gapfreq_rb, gap_len);
        }
        // c) Update beginning
        lastw16_pos[w16] = pos;
        // Update "last seen 0" position
        if (w16 == 0) {
            last0_pos = pos;
        }
    }
    free(lastw16_pos);
}


typedef struct {
    double z_max_tot;
    double z_max_w0;
    size_t ind_tot;
    size_t ind_w0;
} GapFrequencyStats;


static GapFrequencyStats
GapFrequencyArray_calc_maxfreq(GapFrequencyArray *gapfreq, unsigned long long ngaps)
{
    GapFrequencyStats ans = {.z_max_w0 = 0.0, .z_max_tot = 0.0,
        .ind_tot = 0, .ind_w0 = 0};
    // Computation of p-values for all frequencies
    for (size_t i = 1; i < gapfreq->nbins; i++) {
        const GapFrequency *gf = &gapfreq->f[i];
        // Frequency of gap "with zeros" inside
        // Convert binomial distribution to normal through p and cdf/inv.cdf
        const double z_w0 = GapFrequency_calc_z_with0(gf);
        if (fabs(z_w0) > fabs(ans.z_max_w0)) {
            ans.z_max_w0 = z_w0;
            ans.ind_w0 = i;
        }
        // Frequency of gaps: convert binomial distribution to normal
        // through central limiting theorem
        const double mu = (double) ngaps * gf->p_total;
        const double s = sqrt((double) ngaps * gf->p_total * (1.0 - gf->p_total));
        const double z_tot = ((double) gf->ngaps_total - mu) / s;
        if (fabs(z_tot) > fabs(ans.z_max_tot)) {
            ans.z_max_tot = z_tot;
            ans.ind_tot = i;
        }
    }
    return ans;
}


static double gap16_count_test_calc_Ei_min(unsigned long long ngaps)
{
    if (ngaps < 10000000ULL) { // 1e7
        return 0.0;
    } else if (ngaps < 100000000ULL) { // 1e8
        return 100.0;
    } else {
        return 1000.0;
    }
}

/**
 * @brief Calculate the final p-value for the `gap16_count0` test
 */
static TestResults gap16_count0_test_calc_results(const GapFrequencyStats *gf,
    const GapFrequencyStats *gf_rb, double z_sumsq_total)
{
    TestResults ans = TestResults_create("gap16_count0");
    // Make total p-value using corrections based on the geometric distribution
    const double p_max_w0 = sr_geom_cdf(65536, sr_halfnormal_pvalue(fabs(gf->z_max_w0)));
    const double p_max_tot = sr_geom_cdf(65536, sr_halfnormal_pvalue(fabs(gf->z_max_tot)));
    const double p_max_wrb = sr_geom_cdf(65536, sr_halfnormal_pvalue(fabs(gf_rb->z_max_w0)));
    const double p_sumsq_total = sr_halfnormal_pvalue(fabs(z_sumsq_total));

    double p_min = p_max_w0;
    if (p_min > p_max_tot) p_min = p_max_tot;
    if (p_min > p_max_wrb) p_min = p_max_wrb;
    if (p_min > p_sumsq_total) p_min = p_sumsq_total;
    TestResults_set_pmin_ntests(&ans, 4, p_min);
    ans.x = -sr_stdnorm_inv(ans.p);
    if (ans.x < -40.0) { ans.x = -40.0; }
    else if (ans.x > 40.0) { ans.x = 40.0; }
    ans.penalty = PENALTY_GAP16_COUNT0;
    return ans;
}


/**
 * @brief Similar to rda16 ("repeat distance analysis") from gjrand, very sensitive
 * to additive and subtractive lagged Fibonacci generators.
 * @details Resembles classic gap test but analyses all possible (and equal length)
 * intervals simultaneously. It processes input as a sequence of 16-bit words and
 * uses 2^16 = 65536 intervals. The gap with length n looks like as:
 *
 *     [value; x_1; x_2; ...; x_n; value]
 *
 * Of course, gaps (subsequences) with different values at ends may be overlapping.
 * But just as in classic gap test their lengths are collected in one frequency
 * table. It can be considered as simultaneously running 65536 gap tests but
 * with shared frequency table for keeping their results.
 *
 * It also contains two powerful subtests:
 *
 * I. Zeros inside gaps. Calculates number of gaps with zeros  inside for each
 * gap length. It allows to detect additive and subtractive lagged Fibonacci
 * generators with huge lags.
 *
 * II. Gaps with asymmetric boundaries and right boundary duplicates inside.
 * These gaps has the next layout:
 *
 *     [0; x_1; x_2; ...; x_n; value] 
 *
 * Detects additive/subtractive lagged Fibonacci generators and SWB (subtract
 * with borrow) generators.
 */
TestResults gap16_count0_test(GeneratorState *obj, unsigned long long ngaps)
{
    const double p = 1.0 / 65536.0;
    //TestResults ans = TestResults_create("gap16_count0");
    const double Ei_min = gap16_count_test_calc_Ei_min(ngaps);
    if (Ei_min == 0.0) {
        return TestResults_create("gap16_count0");
    }
    const size_t nbins = (size_t) (log(Ei_min / ((double) ngaps * p)) / log(1 - p));
    // Initialize frequency and position tables
    GapFrequencyArray *gapfreq = GapFrequencyArray_create(nbins, p);
    GapFrequencyArray *gapfreq_rb = GapFrequencyArray_create(nbins, p);
    // Print test info
    obj->intf->printf("gap16_count0 test\n");
    obj->intf->printf("  p = %g; ngaps = %llu (2^%.2f or 10^%.2f); nbins = %llu\n",
        p, ngaps,
        sr_log2((double) ngaps), log10( (double) ngaps),
        (unsigned long long) nbins);
    // Test main run
    gap16_count0_mainloop(gapfreq, gapfreq_rb, obj, ngaps);
    // Computation of p-value for sum of squares
    double z_sumsq_total = GapFrequencyArray_sumsq_as_norm(gapfreq, ngaps);
    obj->intf->printf("  z from chi2emp: %g; p = %g\n",
        z_sumsq_total, sr_stdnorm_pvalue(z_sumsq_total));
    // Computation of p-values for all frequencies
    // Note: a lot of printf may be messy but separate printf's for each line
    // are required to provide correct output in a multi-threaded environment.
    GapFrequencyStats gf = GapFrequencyArray_calc_maxfreq(gapfreq, ngaps);
    GapFrequencyStats gf_rb = GapFrequencyArray_calc_maxfreq(gapfreq_rb, ngaps);
    obj->intf->printf("  Frequency analysis for [value ... value] gaps with '0' inside:\n");
    obj->intf->printf("    z_max = %g; p = %g; alpha = %g; index = %d\n",
        gf.z_max_w0, sr_stdnorm_pvalue(gf.z_max_w0), sr_stdnorm_cdf(gf.z_max_w0), (int) gf.ind_w0);
    obj->intf->printf("    ngaps_total = %llu; ngaps_with0 = %llu\n",
        gapfreq->f[gf.ind_w0].ngaps_total, gapfreq->f[gf.ind_w0].ngaps_with0);
    obj->intf->printf("    p_total = %g; p_with0 = %g\n",
        gapfreq->f[gf.ind_w0].p_total, gapfreq->f[gf.ind_w0].p_with0);
    obj->intf->printf("  Frequency analysis for all [value ... value] gaps:\n");
    obj->intf->printf("    z_max = %g; p = %g; alpha = %g; index = %d\n",
        gf.z_max_tot, sr_stdnorm_pvalue(gf.z_max_tot), sr_stdnorm_cdf(gf.z_max_tot), (int) gf.ind_tot);
    obj->intf->printf("  Frequency analysis for [0 ... value] gaps with 'value' inside:\n");
    obj->intf->printf("    z_max = %g; p = %g; alpha = %g; index = %d\n",
        gf_rb.z_max_w0, sr_stdnorm_pvalue(gf_rb.z_max_w0), sr_stdnorm_cdf(gf_rb.z_max_w0), (int) gf_rb.ind_tot);
    obj->intf->printf("    ngaps_total = %llu; ngaps_with0 = %llu\n",
        gapfreq_rb->f[gf_rb.ind_w0].ngaps_total, gapfreq_rb->f[gf_rb.ind_w0].ngaps_with0);
    obj->intf->printf("    p_total = %g; p_with0 = %g\n",
        gapfreq_rb->f[gf_rb.ind_w0].p_total, gapfreq_rb->f[gf_rb.ind_w0].p_with0);
    obj->intf->printf("  Note: remember about Bonferroni correction!\n");
    obj->intf->printf("\n");
    // Make total p-value using corrections based on the geometric distribution
    const TestResults ans = gap16_count0_test_calc_results(&gf, &gf_rb, z_sumsq_total);
    // Output p-value
    obj->intf->printf("  x = %g; p = %g\n", ans.x, ans.p);
    obj->intf->printf("\n");
    // Free buffers
    GapFrequencyArray_free(gapfreq);
    GapFrequencyArray_free(gapfreq_rb);
    return ans;
}

///////////////////////
///// MaxOfT test /////
///////////////////////

/**
 * @brief MaxOfT test from Knuth's TAOCP vol. 2 (3rd edition),
 * Chapter 3.3.2, section H. The chi2emp computation method is taken
 * from TestU01 documentation / source code (just the idea, not the code
 * itself).
 * @details It is usually less sensitive than birthday spacings, collision
 * or gap test but sometimes catches flaws ignored by them: see e.g.
 * `mrg_denglin_4` or `xorshift128`.
 */
TestResults maxoft_test(GeneratorState *obj, const MaxOfTOptions *opts)
{
    const double nbins_dbl = (double) opts->nbins;
    const double Ei = (double) opts->ntuples / nbins_dbl;
    const double norm = 1.0 / pow(2.0, (double) obj->gi->nbits);
    obj->intf->printf("MaxOfT test\n");
    obj->intf->printf("  t = %u; ntuples = %llu; nbins = %lu; norm = %g\n",
        opts->t, opts->ntuples, opts->nbins, norm);
    // Check options validity
    if (opts->t < 2 || opts->t > 256) {
        obj->intf->printf("  Invalid t value\n");
        return TestResults_create("MaxOfT");
    }
    if (opts->ntuples < 10 || opts->t > 256 || opts->nbins < 16 || Ei < 20.0) {
        obj->intf->printf("  Invalid ntuples and/or nbins values\n");
        return TestResults_create("MaxOfT");
    }
    // Accumulate empirical frequencies
    unsigned long long *Oi = calloc(opts->nbins + 1, sizeof(unsigned long long));
    ASSERT_MALLOC_PTR(Oi, "maxoft")

    for (unsigned long long i = 0; i < opts->ntuples; i++) {
        uint64_t u_max = obj->gi->get_bits(obj->state);
        for (unsigned int j = 1; j < opts->t; j++) {
            const uint64_t u = obj->gi->get_bits(obj->state);
            if (u > u_max) {
                u_max = u;
            }
        }
        size_t ind = (size_t) (pow((double) u_max * norm, opts->t) * nbins_dbl);
        Oi[ind]++;
    }
    // Calculate statistics
    TestResults ans = TestResults_create("maxoft");
    ans.penalty = PENALTY_MAXOFT;
    ans.x = 0.0; // chi2emp
    for (unsigned long i = 0; i < opts->nbins; i++) {
        ans.x += calc_chi2emp_term(Oi[i], Ei);
    }
    ans.p = sr_chi2_pvalue(ans.x, opts->nbins - 1);
    ans.alpha = sr_chi2_cdf(ans.x, opts->nbins - 1);
    obj->intf->printf("  x = %g; p = %g\n", ans.x, ans.p);
    obj->intf->printf("\n");
    free(Oi);
    return ans;
}

/////////////////////////////
///// SumCollector test /////
/////////////////////////////


static void sumcollector_calc_p(double *p, unsigned int g, unsigned int nmax)
{
    const size_t nlevels = (size_t) ( (g + 1) * (nmax + 1) );
    long double *g_mat = calloc(nlevels, sizeof(long double));
    ASSERT_MALLOC_PTR(g_mat, "sumcollector_calc_p")
    // g0(n) = d_{0n}
    g_mat[0] = 1.0;
    for (unsigned int i = 1; i <= nmax; i++) {
        g_mat[i] = 0.0;
    }
    // g_g(n) = 1 / factorial(g + 1)
    for (unsigned int i = 1; i <= g; i++) {
        g_mat[(nmax + 1) * i + i] = 1.0 / exp(sr_lgamma(i + 2));
    }
    // Recurrent formula
    for (unsigned int gi = 1; gi <= g; gi++) {
        for (unsigned int ni = gi + 1; ni <= nmax; ni++) {
            g_mat[(nmax + 1) * gi + ni] = (long double) (ni - gi + 1) / (ni + 1) * (
                g_mat[(nmax + 1) * (gi - 1) + (ni - 1)] +
                (long double) gi / (ni - gi) * g_mat[(nmax + 1) * gi + (ni - 1)]
            );
        }
    }
    for (unsigned int i = 0; i <= nmax; i++) {
        p[i] = (double) g_mat[(nmax + 1) * g + i];
    }
    free(g_mat);
}

/**
 * @brief SumCollector test from TestU01 test suite.
 * @details Sensitive to the SWB (subtract with borrow) algorithm, in some cases
 * - even to its versions with lower "luxury levels".
 *
 * References:
 * 1. G. Ugrin-Sparac. On a distribution encountered in the renewal process based
 *    on uniform distribution // Glasnik Matematicki. 1990. V. 25. N 1. P.221-233.
 *    https://web.math.pmf.unizg.hr/glasnik/Vol/vol25no1.html
 * 2. Ugrin-Sparac G. Stochastic investigations of pseudo-random number
 *    generators // Computing. 1991. V. 46. P. 53-65.
 *    https://doi.org/10.1007/BF02239011
 */
TestResults sumcollector_test(GeneratorState *obj, const SumCollectorOptions *opts)
{
    TestResults ans = TestResults_create("sumcollector");
    const unsigned int g = 10, nmax = 49;
    size_t y_cur = 0;
    uint64_t sum = 0, sum_max = (1ull << 32) * g;
    unsigned int shr = (obj->gi->nbits == 32) ? 0 : 32;
    unsigned long long *Oi_vec = calloc(nmax + 1, sizeof(unsigned long long));
    ASSERT_MALLOC_PTR(Oi_vec, "sumcollector_test")
    double *p_vec = calloc(nmax + 1, sizeof(double));
    ASSERT_MALLOC_PTR(p_vec, "sumcollector_test")
    obj->intf->printf("SumCollector test\n");
    obj->intf->printf("  Number of values: %llu (2^%g)\n",
        opts->nvalues, sr_log2((double) opts->nvalues));
    sumcollector_calc_p(p_vec, g, nmax);

    for (unsigned long long i = 0; i < opts->nvalues; i++) {
        uint64_t u = obj->gi->get_bits(obj->state) >> shr;
        uint64_t sum_new = u + sum;
        if (sum_new <= sum_max) {
            sum = sum_new;
            y_cur++;
        } else {
            if (y_cur > nmax) y_cur = nmax;
            Oi_vec[y_cur]++;
            sum = obj->gi->get_bits(obj->state) >> shr;
            y_cur = 1;
        }
    }
    unsigned long long Oi_sum = 0;
    for (int i = 0; i < 50; i++) {
        Oi_sum += Oi_vec[i];
    }

    unsigned long df = 0;
    ans.penalty = PENALTY_SUMCOLLECTOR;
    ans.x = 0.0;
    for (size_t i = 0; i < 50; i++) {
        double Ei = p_vec[i] * (double) Oi_sum;
        if (Ei >= 10.0) {
            ans.x += calc_chi2emp_term(Oi_vec[i], Ei);
            df++;
        }
    }
    df--;
    ans.p = sr_chi2_pvalue(ans.x, df);
    ans.alpha = sr_chi2_cdf(ans.x, df);
    // Output p-value
    obj->intf->printf("  Number of sums: %llu (2^%g)\n",
        Oi_sum, sr_log2((double) Oi_sum));
    obj->intf->printf("  x = %g; p = %g; df = %lu\n", ans.x, ans.p, df);
    obj->intf->printf("\n");
    // Free buffers
    free(Oi_vec);
    free(p_vec);
    return ans;
}

/////////////////////
///// mod3 test /////
/////////////////////

static inline uint32_t mod3_update_tuple(GeneratorState *obj,
    uint32_t tuple, unsigned int ntuples)
{
    const uint32_t d = (uint32_t) (obj->gi->get_bits(obj->state) % 3u);
    return (tuple * 3u + d) % ntuples;
}

/**
 * @brief Calculate \f$ \Psi^2_9 \f$, the ordinary chi-squared statistics
 * for the obtained tuples (without taking into account their dependence)
 */
static double mod3_calc_psi2_9(const unsigned long long *Oi,
    unsigned int ntuples, unsigned long long nvalues)
{
    const double Ei_9 = (double) nvalues / (double) ntuples;
    double psi2_9 = 0.0;
    for (unsigned int i = 0; i < ntuples; i++) {
        psi2_9 += calc_chi2emp_term(Oi[i], Ei_9);
    }
    return psi2_9;
}

/**
 * @brief Calculate \f$ \Psi^2_8 \f$, the ordinary chi-squared statistics
 * for the obtained tuples but by considering the `(*,0)`, `(*,1)`, `(*,2)`
 * and `(*,3)` tuples as one tuple. It is equivalent to computation of
 * the chi-squared statistics for tuples with 8 elements.
 */
static double mod3_calc_psi2_8(const unsigned long long *Oi,
    unsigned int ntuples, unsigned long long nvalues)
{
    const double Ei_8 = (double) nvalues / (double) (ntuples / 3);
    double psi2_8 = 0.0;
    for (unsigned int i = 0; i < ntuples; i += 3) {
        unsigned long long Oi_8 = 0.0;
        for (unsigned int j = 0; j < 3; j++) {
            Oi_8 += Oi[i + j];
        }
        psi2_8 += calc_chi2emp_term(Oi_8, Ei_8);
    }
    return psi2_8;
}

/**
 * @brief Calculate \f$ \Psi^2_8 \f$, the ordinary chi-squared statistics
 * for the obtained tuples but by considering the `(*,a,b)` tuples as one
 * tuple; `a=0,1,2,3` and `b=0,1,2,3`. It is equivalent to computation of
 * the chi-squared statistics for tuples with 7 elements.
 */
static double mod3_calc_psi2_7(const unsigned long long *Oi,
    unsigned int ntuples, unsigned long long nvalues)
{
    const double Ei_7 = (double) nvalues / (double) (ntuples / 9);
    double psi2_7 = 0.0;
    for (unsigned int i = 0; i < ntuples; i += 9) {
        unsigned long long Oi_7 = 0.0;
        for (unsigned int j = 0; j < 9; j++) {
            Oi_7 += Oi[i + j];
        }
        psi2_7 += calc_chi2emp_term(Oi_7, Ei_7);
    }
    return psi2_7;
}


static unsigned int mod3_get_ntuples(unsigned int tuple_size)
{
    unsigned int ntuples = 1;
    for (unsigned int i = 0; i < tuple_size; i++) {
        ntuples *= 3;
    }
    return ntuples;
}

/**
 * @brief A simplified version of `mod3` test from gjrand.
 * @details Detects some generators with nonlinear mappings, e.g. `flea32x1`
 * by Bob Jenkins or `ara32` from PractRand 0.94. These transformations are
 * based on combinations of additions and cyclic rotations; and multiplication
 * by 3 can be represented as a combination of left shift and addition.
 *
 * At larger samples (about 2^30 values) it catches 32-bit LCGs with (even
 * with prime modulus and shr3 (xorshift32).
 *
 * This test is a modification of Marsaglia's monkey test and uses overlapping
 * tuples, so refinements of the chi-square test described in [1-3] are required.
 * Useful patterns (tuples templates) to calculate them from one Oi table:
 *
 *     (*,0,0)-0, (*,0,1)-1, (*,0,2)-2
 *     (*,1,0)-3, (*,1,1)-4, (*,1,2)-5
 *     (*,2,0)-6, (*,2,1)-7, (*,2,2)-8
 *
 * Note: the \f$ \Delta^2\Psi^2_9 \f$ statistics becomes insensitive to the flaws
 * of `ara32` and `ara64` generators. Use the \f$ \Delta\Psi^2_9 \f$ statistics
 * instead!
 *
 * References:
 *
 * 1. Marsaglia G., Zaman A. Monkey tests for random number generators //
 *    Computers & Mathematics with Applications. 1993. V. 26. N 9. P. 1-10.
 *    doi:10.1016/0898-1221(93)90001-C.
 * 2. Good I.J. The serial test for sampling numbers and other tests for
 *    randomness // Mathematical Proceedings of the Cambridge Philosophical
 *    Society. 1953. V. 49 N 2. P. 276-284. doi:10.1017/S030500410002836X
 * 3. Rukhin A. L. Testing randomness: a suite of statistical procedures
 *    Theory Probab. Appl. 2000. V. 45. N 1. P. 111-132
 *    doi:10.1137/S0040585X97978087
 * 4. https://sourceforge.net/p/pracrand/discussion/366935/thread/78c0a9aad2/
 * 
 * @param opts  Test options (nvalues - sample size, number of values)
 */
TestResults mod3_test(GeneratorState *obj, const Mod3Options *opts)
{
    TestResults ans = TestResults_create("mod3");
    ans.penalty = PENALTY_MOD3;
    if (opts->tuple_size < 2 || opts->tuple_size > 24) {
        obj->intf->printf("mod3 test: invalid tuple size\n");
        return ans;
    }
    const unsigned int ntuples = mod3_get_ntuples(opts->tuple_size);
    if (opts->nvalues < 64*ntuples) {
        obj->intf->printf("mod3 test: sample size is too small\n");
        return ans;
    }
    unsigned long long *Oi = calloc(ntuples, sizeof(unsigned long long));
    ASSERT_MALLOC_PTR(Oi, "mod3_test")
    uint32_t tuple = 0;
    obj->intf->printf("mod3 test\n");
    obj->intf->printf("  Sample size: %llu (2^%.2f) values\n",
        opts->nvalues, sr_log2((double) opts->nvalues));
    obj->intf->printf("  tuple_size = %u; ntuples = %u\n",
        opts->tuple_size, ntuples);
    for (unsigned int i = 0; i < opts->tuple_size; i++) {
        tuple = mod3_update_tuple(obj, tuple, ntuples);
    }
    for (unsigned long long i = 0; i < opts->nvalues; i++) {
        Oi[tuple]++;
        tuple = mod3_update_tuple(obj, tuple, ntuples);
    }
    const double psi2_9 = mod3_calc_psi2_9(Oi, ntuples, opts->nvalues);
    const double psi2_8 = mod3_calc_psi2_8(Oi, ntuples, opts->nvalues);
    const double psi2_7 = mod3_calc_psi2_7(Oi, ntuples, opts->nvalues);
    free(Oi);
    // Calculate and show all possible statistics
    const double psi2_9_zstd = sr_chi2_to_stdnorm(psi2_9, ntuples - 1);
    const double dpsi2_9 = psi2_9 - psi2_8;
    const double dpsi2_9_zstd = sr_chi2_to_stdnorm(dpsi2_9, 2*ntuples/3);
    const double d2psi2_9 = psi2_9 - 2.0*psi2_8 + psi2_7;
    const double d2psi2_9_zstd = sr_chi2_to_stdnorm(d2psi2_9, 4*ntuples/9); // 1-2/3+1/9;
    obj->intf->printf("  psi^2_%u    = %g; z = %g\n",
        opts->tuple_size,     psi2_9, psi2_9_zstd);
    obj->intf->printf("  Dpsi^2_%u   = %g; z = %g\n",
        opts->tuple_size - 1, dpsi2_9, dpsi2_9_zstd);
    obj->intf->printf("  D^2psi^2_%u = %g; z = %g\n",
        opts->tuple_size - 2, d2psi2_9, d2psi2_9_zstd);
    // Calculate the output statistics
    ans.x = dpsi2_9_zstd;
    ans.p = sr_stdnorm_pvalue(ans.x);
    ans.alpha = sr_stdnorm_cdf(ans.x);
    obj->intf->printf("  z = %g; p = %g\n", ans.x, ans.p);
    obj->intf->printf("\n");
    return ans;
}

//////////////////////////////////////////
///// Frequency tests implementation /////
//////////////////////////////////////////

/**
 * @brief Monobit frequency test.
 */
TestResults monobit_freq_test(GeneratorState *obj, const MonobitFreqOptions *opts)
{
    int sum_per_byte[256];
    unsigned long long len = opts->nvalues;
    unsigned long long nbits_total = len * obj->gi->nbits;
    TestResults ans;
    ans.name = "MonobitFreq";
    obj->intf->printf("Monobit frequency test\n");
    obj->intf->printf("  Number of bits: %llu (2^%.2f)\n", nbits_total,
        log((double) nbits_total) / log(2.0));
    for (size_t i = 0; i < 256; i++) {
        uint8_t u = (uint8_t) i;
        sum_per_byte[i] = 0;
        for (size_t j = 0; j < 8; j++) {
            if ((u & 0x1) != 0) {
                sum_per_byte[i]++;
            }
            u >>= 1;
        }
        sum_per_byte[i] -= 4;
    }
    int64_t bitsum = 0;
    unsigned int nbytes = obj->gi->nbits / 8;
    for (unsigned long long i = 0; i < len; i++) {
        uint64_t u = obj->gi->get_bits(obj->state);
        for (unsigned int j = 0; j < nbytes; j++) {
            bitsum += sum_per_byte[u & 0xFF];
            u >>= 8;
        }
    }
    ans.penalty = PENALTY_FREQ;
    ans.x = fabs((double) bitsum) / sqrt((double) (len * obj->gi->nbits));
    ans.p = sr_stdnorm_pvalue(ans.x);
    ans.alpha = sr_stdnorm_cdf(ans.x);
    obj->intf->printf("  sum = %lld; x = %g; p = %g\n",
        bitsum, ans.x, ans.p);
    obj->intf->printf("\n");
    return ans;
}


static int cmp_doubles(const void *aptr, const void *bptr)
{
    double aval = *((double *) aptr), bval = *((double *) bptr);
    if (aval < bval) return -1;
    else if (aval == bval) return 0;
    else return 1;
}


/**
 * @brief Frequencies of n-bit words.
 */
TestResults nbit_words_freq_test(GeneratorState *obj,
    const NBitWordsFreqOptions *opts)
{
    const size_t nbins = (size_t) (1ULL << opts->bits_per_word);
    const unsigned int nwords_per_num = obj->gi->nbits / opts->bits_per_word;
    const unsigned long long block_len = nbins * opts->average_freq / nwords_per_num;
    const unsigned long long nwords = nwords_per_num * block_len;
    const uint64_t mask = nbins - 1;
    double *chi2 = calloc(opts->nblocks, sizeof(double));
    size_t *wfreq = calloc(nbins, sizeof(size_t));

    TestResults ans;
    if (opts->bits_per_word == 8) {
        ans.name = "BytesFreq";
        obj->intf->printf("Byte frequency test\n");
    } else {
        ans.name = "WordsFreq";
        obj->intf->printf("%u-bit words frequency test\n", opts->bits_per_word);
    }
    obj->intf->printf("  nblocks = %lld; block_len = %lld\n",
            (unsigned long long) opts->nblocks,
            (unsigned long long) block_len);
    for (size_t ii = 0; ii < opts->nblocks; ii++) {
        for (size_t i = 0; i < nbins; i++) {
            wfreq[i] = 0;
        }
        for (size_t i = 0; i < block_len; i++) {
            uint64_t u = obj->gi->get_bits(obj->state);
            for (size_t j = 0; j < nwords_per_num; j++) {
                wfreq[u & mask]++;
                u >>= opts->bits_per_word;
            }
        }
        chi2[ii] = 0;
        double Ei = (double) nwords / (double) nbins;
        for (size_t i = 0; i < nbins; i++) {
            chi2[ii] += calc_chi2emp_term(wfreq[i], Ei);
        }
    }
    // Kolmogorov-Smirnov test
    qsort(chi2, opts->nblocks, sizeof(double), cmp_doubles);
    double D = 0.0;
    for (size_t i = 0; i < opts->nblocks; i++) {
        double f = sr_chi2_cdf(chi2[i], (unsigned long) (nbins - 1));
        double idbl = (double) i;
        double Dplus = (idbl + 1.0) / (double) opts->nblocks - f;
        double Dminus = f - idbl / (double) opts->nblocks;
        if (Dplus > D) D = Dplus;
        if (Dminus > D) D = Dminus;
    }
    double sqrt_nblocks = sqrt((double) opts->nblocks);
    double K = sqrt_nblocks * D + 1.0 / (6.0 * sqrt_nblocks);
    ans.penalty = PENALTY_FREQ;
    ans.x = K;
    ans.p = sr_ks_pvalue(K);
    ans.alpha = 1.0 - ans.p;
    obj->intf->printf("  K = %g, p = %g\n", K, ans.p);
    obj->intf->printf("\n");
    free(chi2);
    free(wfreq);
    return ans;
}



/**
 * @brief Bytes frequency test.
 */
TestResults byte_freq_test(GeneratorState *obj)
{
    NBitWordsFreqOptions opts = {.bits_per_word = 8, .average_freq = 1024,
        .nblocks = 4096};
    return nbit_words_freq_test(obj, &opts);
}

/**
 * @brief 16-bit words frequency test.
 */
TestResults word16_freq_test(GeneratorState *obj)
{
    NBitWordsFreqOptions opts = {.bits_per_word = 16, .average_freq = 32,
        .nblocks = 4096};
    return nbit_words_freq_test(obj, &opts);
}


///////////////////////////////////////////////
///// Interfaces (wrappers) for batteries /////
///////////////////////////////////////////////

TestResults monobit_freq_test_wrap(GeneratorState *obj, const void *udata)
{
    return monobit_freq_test(obj, udata);
}

TestResults byte_freq_test_wrap(GeneratorState *obj, const void *udata)
{
    (void) udata;
    return byte_freq_test(obj);
}

TestResults word16_freq_test_wrap(GeneratorState *obj, const void *udata)
{
    (void) udata;
    return word16_freq_test(obj);
}


TestResults nbit_words_freq_test_wrap(GeneratorState *obj, const void *udata)
{
    return nbit_words_freq_test(obj, udata);
}

TestResults bspace_nd_test_wrap(GeneratorState *obj, const void *udata)
{
    return bspace_nd_test(obj, udata);
}

TestResults bspace4_8d_decimated_test_wrap(GeneratorState *obj, const void *udata)
{
    const BSpace4x8dDecimatedOptions *opts = udata;
    return bspace4_8d_decimated_test(obj, opts->step);
}


TestResults collisionover_test_wrap(GeneratorState *obj, const void *udata)
{
    return collisionover_test(obj, udata);
}

TestResults gap_test_wrap(GeneratorState *obj, const void *udata)
{
    return gap_test(obj, udata);
}

TestResults gap16_count0_test_wrap(GeneratorState *obj, const void *udata)
{
    const Gap16Count0Options *opts = udata;
    return gap16_count0_test(obj, opts->ngaps);
}

TestResults maxoft_test_wrap(GeneratorState *obj, const void *udata)
{
    const MaxOfTOptions *opts = udata;
    return maxoft_test(obj, opts);
}

TestResults mod3_test_wrap(GeneratorState *obj, const void *udata)
{
    return mod3_test(obj, udata);
}

TestResults sumcollector_test_wrap(GeneratorState *obj, const void *udata)
{
    return sumcollector_test(obj, udata);
}
