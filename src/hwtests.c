/**
 * @file hwtests.c
 * @brief Hamming weights bases tests implementation. They include two groups
 * of tests: `hamming_ot` (similar to the DC6 test from Practrand) and
 * `hamming_distr` (developed by A.L.Voskov).
 * @copyright
 * (c) 2024-2026 Alexey L. Voskov, Lomonosov Moscow State University.
 * alvoskov@gmail.com
 *
 * This software is licensed under the MIT license.
 */
#include "smokerand/hwtests.h"
#include "smokerand/specfuncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>

//////////////////////////////////////////
///// hamming_ot test implementation /////
//////////////////////////////////////////

typedef struct _ByteStreamGenerator {
    const GeneratorInfo *gen; ///< Used generator
    void *state; ///< PRNG state
    uint64_t buffer; ///< Buffer with PRNG raw data
    size_t nbytes; ///< Number of bytes returned by the generator
    size_t bytes_left; ///< Number of bytes left in the buffer
    uint8_t (*get_byte)(struct _ByteStreamGenerator *obj);
} ByteStreamGenerator;


uint8_t ByteStreamGenerator_getbyte(ByteStreamGenerator *obj)
{
    if (obj->bytes_left == 0) {
        obj->buffer = obj->gen->get_bits(obj->state);
        obj->bytes_left = obj->nbytes;
    }
    uint8_t out = obj->buffer & 0xFF;
    obj->buffer >>= 8;
    obj->bytes_left--;
    return out;
}

uint8_t ByteStreamGenerator_getbyte_low1(ByteStreamGenerator *obj)
{
    if (obj->bytes_left == 0) {
        obj->buffer = 0;
        for (int i = 0; i < 64; i++) {
            obj->buffer = (obj->buffer >> 1) | (obj->gen->get_bits(obj->state) << 63);
        }
        obj->bytes_left = 8;
    }
    uint8_t out = obj->buffer & 0xFF;
    obj->buffer >>= 8;
    obj->bytes_left--;
    return out;
}

uint8_t ByteStreamGenerator_getbyte_low8(ByteStreamGenerator *obj)
{
    if (obj->bytes_left == 0) {
        obj->buffer = 0;
        for (int i = 0; i < 8; i++) {
            obj->buffer = (obj->buffer >> 8) | (obj->gen->get_bits(obj->state) << 56);
        }
        obj->bytes_left = 8;
    }
    uint8_t out = obj->buffer & 0xFF;
    obj->buffer >>= 8;
    obj->bytes_left--;
    return out;
}



/**
 * @details It DOESN'T OWN the PRNG state kept in gs->state!
 */
void ByteStreamGenerator_init(ByteStreamGenerator *obj,
    GeneratorState *gs, UseBitsMode use_bits)
{
    obj->gen = gs->gi;
    obj->state = gs->state;
    obj->nbytes = gs->gi->nbits / 8;
    obj->bytes_left = 0;
    switch (use_bits) {
    case USE_BITS_ALL:
        obj->get_byte = ByteStreamGenerator_getbyte;
        break;

    case USE_BITS_LOW8:
        obj->get_byte = ByteStreamGenerator_getbyte_low8;
        break;

    case USE_BITS_LOW1:
        obj->get_byte = ByteStreamGenerator_getbyte_low1;
        break;

    default:
        obj->get_byte = ByteStreamGenerator_getbyte;
        break;
    }
}




/**
 * @brief Keeps the Hamming weight tuple counter and theoretical probability
 */
typedef struct {
    unsigned long long count; ///< Empirical frequency (counter)
    double p; ///< Probability of the corresponding tuple
} HammingWeightsTuple;


typedef struct {
    HammingWeightsTuple *tuples;
    size_t len;
    int reduced;
} HammingTuplesTable;


void HammingTuplesTable_init(HammingTuplesTable *obj,
    unsigned int code_nbits, unsigned int tuple_size,
    const double *code_to_prob)
{
    const uint64_t code_mask = (1ull << code_nbits) - 1;
    obj->len = (size_t) (1ULL << code_nbits * tuple_size);
    obj->tuples = calloc(obj->len, sizeof(HammingWeightsTuple));
    obj->reduced = 0;
    ASSERT_MALLOC_PTR(obj->tuples, "HammingTuplesTable_init");
    // Calculate probabilities of tuples
    // (idea is taken from PractRand)
    for (size_t i = 0; i < obj->len; i++) {
        uint64_t tmp = i;
        obj->tuples[i].p = 1.0;
        for (unsigned int j = 0; j < tuple_size; j++) {
            obj->tuples[i].p *= code_to_prob[tmp & code_mask];
            tmp >>= code_nbits;
        }
    }
}


size_t HammingWeightsTuple_reduce_table(HammingWeightsTuple *info, double Ei_min, size_t len)
{
    // Calculate minimal probability for the bin
    unsigned long long count_total = 0;
    for (size_t i = 0; i < len; i++) {
        count_total += info[i].count;
    }
    const double p_min = Ei_min / (double) count_total;
    // Bins reduction
    int reduced = 0;
    while (!reduced) {
        size_t out_len = 0, inp_pos = 0;
        reduced = 1;
        while (inp_pos < len) {
            if (info[inp_pos].p >= p_min) {
                // Good bin
                info[out_len++] = info[inp_pos++];
            } else if (inp_pos != len - 1 &&
                (out_len == 0 || info[out_len - 1].p > info[inp_pos + 1].p)) {
                // Bin with low p: attach to the neighbour from the right
                // E.g.: 26 27 | 5* 2 50 => 27 27 7 | ? 50*
                info[out_len] = info[inp_pos++];
                info[out_len].p += info[inp_pos].p;
                info[out_len].count += info[inp_pos].count;
                out_len++; inp_pos++;
                reduced = 0;
            } else {
                // Bin with low p: attach to the neighbour from the left
                // E.g.: 26 27 | 5* 130 50 => 26 32 | ? 130* 50
                info[out_len - 1].p += info[inp_pos].p;
                info[out_len - 1].count += info[inp_pos].count;
                inp_pos++;
                reduced = 0;
            }
        }
        len = out_len;
    }
    return len;
}

double HammingTuplesTable_calc_Ei_min(const HammingTuplesTable *obj)
{
    unsigned long long count_total = obj->tuples[0].count;
    double p_min = obj->tuples[0].p;
    for (size_t i = 1; i < obj->len; i++) {
        count_total += obj->tuples[i].count;
        if (obj->tuples[i].p < p_min) {
            p_min = obj->tuples[i].p;
        }
    }
    return p_min * (double) count_total;        
}

/**
 * @brief Obtain results using the frequence table reduction, i.e.
 * concatenation of bins. It uses some empirical renormalization based on
 * constants obtained by Monte Carlo method.
 */
TestResults HammingTuplesTable_get_results_concat_bins(HammingTuplesTable *obj)
{
    static const double NORM_STD = 1.3; // Empirical standard deviation
    // Concatenate low-populated bins
    const size_t nbins_max = 250000;
    double Ei_min = 250.0;
    do {
        obj->len = HammingWeightsTuple_reduce_table(obj->tuples, Ei_min, obj->len);
        Ei_min *= 2;
    } while (obj->len > nbins_max);
    obj->reduced = 1;
    // chi2 test (with more accurate g-test statistics)
    // chi2emp = 2\sum_i O_i * ln(O_i / E_i)
    unsigned long long count_total = 0;
    for (size_t i = 0; i < obj->len; i++) {
        count_total += obj->tuples[i].count;
    }
    TestResults ans = TestResults_create("hamming_ot");
    ans.x = 0;
    for (size_t i = 0; i < obj->len; i++) {
        const double Ei = (double) count_total * obj->tuples[i].p;
        const double Oi = (double) obj->tuples[i].count;
        if (Oi > DBL_EPSILON) {
            ans.x += 2.0 * Oi * log(Oi / Ei);
        }
    }
    ans.penalty = PENALTY_HAMMING_OT;
    ans.x = sr_chi2_to_stdnorm_approx(ans.x, (unsigned long) (obj->len - 1)) / NORM_STD;
    ans.p = sr_stdnorm_pvalue(ans.x);
    ans.alpha = sr_stdnorm_cdf(ans.x);
    return ans;
}

/**
 * @brief Obtain results without concatenation of bins.
 * @details See the `mod3_test` documentation for more details and references
 * about the used version of the chi-squared test.
 *
 * References:
 *
 * 1. Marsaglia G., Zaman A. Monkey tests for random number generators //
 *    Computers & Mathematics with Applications. 1993. V. 26. N 9. P. 1-10.
 *    doi:10.1016/0898-1221(93)90001-C.
 * 2. Good I.J. The serial test for sampling numbers and other tests for
 *    randomness // Mathematical Proceedings of the Cambridge Philosophical
 *    Society. 1953. V. 49 N 2. P. 276-284. doi:10.1017/S030500410002836X
 */
TestResults HammingTuplesTable_get_results_all_bins(const HammingTuplesTable *obj)
{
    unsigned long long count_total = 0;
    for (size_t i = 0; i < obj->len; i++) {
        count_total += obj->tuples[i].count;
    }
    double psi2_9 = 0.0, psi2_8 = 0.0;
    for (size_t i = 0; i < obj->len; i++) {
        const double Ei = (double) count_total * obj->tuples[i].p;
        psi2_9 += calc_chi2emp_term(obj->tuples[i].count, Ei);
    }
    for (size_t i = 0; i < obj->len; i += 4) {
        unsigned long long Oi = 0;
        double p_sum = 0.0;
        for (size_t j = 0; j < 4; j++) {
            p_sum += obj->tuples[i + j].p;
            Oi += obj->tuples[i + j].count;
        }
        const double Ei = (double) count_total * p_sum;
        psi2_8 += calc_chi2emp_term(Oi, Ei);
    }
    TestResults ans = TestResults_create("hamming_ot");
    ans.penalty = PENALTY_HAMMING_OT;
    ans.x = sr_chi2_to_stdnorm(psi2_9 - psi2_8, (unsigned long) (3*obj->len / 4));
    ans.p = sr_stdnorm_pvalue(ans.x);
    ans.alpha = sr_stdnorm_cdf(ans.x);
    return ans;
}


void HammingTuplesTable_print_reduced_info(const HammingTuplesTable *obj, const CallerAPI *intf)
{
    if (obj->reduced) {
        intf->printf("   Number of bins after reduction: %llu\n",
            (unsigned long long) obj->len);
    } else {
        intf->printf("   No bins reduction was performed\n");
    }
}

/**
 * @brief Calculates statistics for Hamming DC6 test using the filled table
 * of overlapping tuples frequencies. The g-test (refined chi-square test)
 * is used. Obtained random value is converted to the normal distribution
 * using asymptotic approximation from the `chi2_to_stdnorm` function.
 * @details Two modes are implemented here:
 *
 * - If the sample is large enough then the classical statitic for the
 *   the monkey test is used.
 * - If the sample is small - then concatenation of bins is required and
 *   the final statistic is calibrated by means of some reference generator
 *   (stream cipher) by means of Monte Carlo method.
 */
TestResults HammingTuplesTable_get_results(HammingTuplesTable *obj)
{
    if (HammingTuplesTable_calc_Ei_min(obj) < 5.0) {
        return HammingTuplesTable_get_results_concat_bins(obj);
    } else {
        return HammingTuplesTable_get_results_all_bins(obj);
    }
}

void HammingTuplesTable_destruct(HammingTuplesTable *obj)
{
    free(obj->tuples);
    obj->tuples = NULL;
}


/**
 * @brief Converts number of samples (bytes or words) to number of generated
 * tuples (not tuples types)
 */
unsigned long long hamming_ot_nbytes_to_ntuples(unsigned long long nbytes,
    unsigned int nbits, HammingOtMode mode)
{
    unsigned long long ntuples = nbytes;
    // Note: tuples are overlapping, i.e. one new tuple digit means
    // one new tuple.
    switch (mode) {
    case HAMMING_OT_VALUES:
        // Each PRNG output is converted to tuple digits
        ntuples = nbytes * 8 / nbits;
        break;
    case HAMMING_OT_BYTES:
        // Each byte is converted to tuple digit
        ntuples = nbytes;
        break;
    case HAMMING_OT_BYTES_LOW8:
        // Only lower bytes of PRNG outputs are converted to tuple digits
        ntuples = nbytes * 8 / nbits;
        break;
    case HAMMING_OT_BYTES_LOW1:
        // Only lower bits of PRNG outputs are converted to tuple digits
        ntuples = nbytes / nbits;
        break;
    default:
        ntuples = nbytes;
        break;
    }
    return ntuples;
}

/**
 * @brief Print the information about "Hamming DC6" test settings, especially
 * about input stream processing mode.
 */
static void hamming_ot_test_print_info(GeneratorState *obj, const HammingOtOptions *opts,
    unsigned long long ntuples)
{
    obj->intf->printf("Hamming weights based tests (overlapping tuples)\n");
    obj->intf->printf("  Sample size, bytes:     %llu (2^%.2f or 10^%.2f)\n",
        opts->nbytes, sr_log2((double) opts->nbytes), log10((double) opts->nbytes));
    obj->intf->printf("  Tuples to be generated: %llu (2^%.2f or 10^%.2f)\n",
        ntuples, sr_log2((double) ntuples), log10((double) ntuples));
    switch (opts->mode) {
    case HAMMING_OT_VALUES:
        obj->intf->printf("  Mode: process %d-bit words of PRNG output directly\n",
            (int) obj->gi->nbits);
        break;
    case HAMMING_OT_BYTES:
        obj->intf->printf("  Mode: process PRNG output as a stream of bytes\n",
            (int) obj->gi->nbits);
        break;
    case HAMMING_OT_BYTES_LOW1:
        obj->intf->printf("  Mode: byte stream made of lower bits (bit 0) of PRNG values\n");
        break;
    case HAMMING_OT_BYTES_LOW8:
        obj->intf->printf("  Mode: byte stream made of 8 lower bits (bit 7..0) of PRNG values\n");
        break;
    }
}

/**
 * @brief Fills tables for conversion of Hamming weights to its codes (tuple digits)
 * Takes into account both output size of PRNG (32 or 64 bits) and output stream mode
 * (bytes or 32/64-bit words).
 * @param[in]  obj          Information about used PRNG and its state
 * @param[in]  opts         Hamming overlapping tuples test options.
 * @param[out] code_to_prob Buffer for probabilities of codes. They are calculated
 *                          from the binomial distribution. It is supposed that
 *                          only 4 codes (0, 1, 2, 3) are possible
 * @return Pointer to the table of codes of Hamming weights.
 */
static const uint8_t *hamming_ot_fill_hw_tables(GeneratorState *obj,
    const HammingOtOptions *opts, double *code_to_prob)
{
    // Select the right table for recoding Hamming weights to codes
    unsigned int nweights = 0;
    const uint8_t *hw = NULL;
    if (opts->mode != HAMMING_OT_VALUES) {
        // 2-bit codes for Hamming weights 
        //                                   0  1  2  3  4  5  6  7  8
        // The original codes from PractRand
        //static const uint8_t hw_to_code[]={0, 0, 1, 1, 2, 2, 3, 3, 0};
        // Our custom code (needed to get rid of Monte Carlo method calibration)
        static const uint8_t hw_to_code[] = {0, 0, 0, 1, 2, 1, 3, 3, 3};
        hw = hw_to_code;
        nweights = 9;
        // binopdf(0:8,8,0.5) * 256:          1  8 28 56 70 56 28  8  1
    } else if (obj->gi->nbits == 32) {
        // Our custom table of hw->code table for 32-bit words
        // sum(binopdf(0:13, 32,0.5)) ans = 0.1885
        // sum(binopdf(14:15,32,0.5)) ans = 0.2415
        // sum(binopdf(16:17,32,0.5)) ans = 0.2717
        // sum(binopdf(18:32,32,0.5)) ans = 0.2983
        static const uint8_t hw32_to_code[] = {
            0, 0, 0, 0, 0, 0, 0, 0, // 0-7
            0, 0, 0, 0, 0, 0, 1, 1, // 8-15
            2, 2, 3, 3, 3, 3, 3, 3, // 16-23
            3, 3, 3, 3, 3, 3, 3, 3,  3}; // 24-32
        hw = hw32_to_code;
        nweights = 33;
    } else if (obj->gi->nbits == 64) {
        // Our custom table of hw-code table for 64-bit words
        // sum(binopdf(0:28,64,0.5)) ans = 0.1909
        // sum(binopdf(29:31,64,0.5)) ans = 0.2595
        // sum(binopdf(32:35,64,0.5)) ans = 0.3588
        // sum(binopdf(36:64,64,0.5)) ans = 0.1909
        static const uint8_t hw64_to_code[] = {
            0, 0, 0, 0, 0, 0, 0, 0, // 0-7
            0, 0, 0, 0, 0, 0, 0, 0, // 8-15
            0, 0, 0, 0, 0, 0, 0, 0, // 16-23
            0, 0, 0, 0, 0, 1, 1, 1, // 24-31
            2, 2, 2, 2, 3, 3, 3, 3, // 32-39
            3, 3, 3, 3, 3, 3, 3, 3, // 40-47
            2, 2, 3, 3, 3, 3, 3, 3, // 48-57
            3, 3, 3, 3, 3, 3, 3, 3,  3}; // 56-64
        hw = hw64_to_code;
        nweights = 65;
    } else {
        fprintf(stderr, "Internal error");
        exit(1);
    }
    // Calculate probabilities for codes using p.d.f.
    // for binomial distribution
    for (int i = 0; i < 4; i++) {
        code_to_prob[i] = 0.0;
    }
    for (unsigned int i = 0; i < nweights; i++) {
        code_to_prob[hw[i]] += sr_binomial_pdf(i, nweights - 1, 0.5);
    }
    return hw;
}



/**
 * @brief Hamming weights based test that uses overlapping tuple; it is
 * a modification of DC6-9x1Bytes-1 from PractRand by Chris Doty-Humphrey.
 * @details The test was suggested by Chris Doty-Humphrey, the developer
 * of PractRand test suite. Actually it is a family of algorithms that
 * can analyse bytes, 16-bit, 32-bit and 64-bit chunks. The DC6-9x1Bytes-1
 * modification works with bytes and includes the next steps:
 *
 * 1. Input stream is analysed as a sequence of bytes.
 * 2. Each byte is converted to its Hamming weight (number of 1's).
 * 3. Hamming weight is transformed two-bit binary code using a pre-defined
 *    table. The default settings are tuples from 9 codes.
 *    (number of tuple types: `ntuples = 4^9 = 262144`)
 * 4. A set of overlapping tuples (nsamples, much greater than ntuples) is
 *    formed from the stream, the principle is similar to G.Marsaglia
 *    "monkey tests". Number of tuples of each type is counted, histogram,
 *    i.e. Ei values, are formed. The histogram has `ntuples` bins.
 * 5. The obtained histogram is analysed for bins with small amounts of
 *    elements (<= Ei_min = 25). Such bins are concatenated with neighbours.
 * 6. g-test (slightly more accurate modification of chi-square test) is
 *    appled to the obtained histogram. Then the obtained chi2emp is
 *    transformed to the zemp (standard normal distribution) by some
 *    asymptotic formula.
 * 7. The obtained zemp is recalibrated by some empirical data to improve
 *    the p-values accuracy. The inaccuracy is caused by possible dependencies
 *    between different frequencies (just as in "monkey test"). But the step
 *    with bins concatenation makes theoretical approach problematic. So
 *    Monte-Carlo approach with CSPRNG (HC-256?) was used.
 * 8. p-value is calculated for the obtained zemp.
 *
 * WARNING! This description is reverse engineered from the PractRand source
 * code by A.L.Voskov and may be inaccurate. Some simplifications were made:
 *
 * 1. Codes reordering was excluded.
 * 2. All generalizations for different shifts/settings were excluded (they
 *    are not used in the default PractRand tests battery).
 * 3. Sophisticated scheme with bits mixing during tuples formation was
 *    excluded (probably the author had some ideas about sorting by
 *    probabilities?)
 * 4. A simpler and less accurate recalibration scheme was developed and used.
 *
 * Also a new mode that processes the whole output of PRNG not byte-by-byte
 * was implemented. So the name was changed from "DC6" to "ot" (overlapping
 * tuples): it is not a reimplementation of DC6 from PractRand but similar
 * test based on ideas from it.
 *
 * The test easily detects low-grade PRNGs such as lcg69069, randu, 32-bit,
 * 64-bit and 128-bit xorshift without output scramblers. If only lower bit is
 * analysed - it detects SWB and SWBW (Subtract-with-Borrow + "Weyl sequence").
 * SWBW passes BigCrush but not PractRand. For such detection the ordering of
 * lower bits in the output is very important.
 *
 * About penalties for the test failure:
 *
 * - `HAMMING_OT_BYTES_LOW1` mode: `PENALTY_HAMMING_LOW1` penalty.
 * - all other modes: `PENALTY_HAMMING_OT` penalty.
 * 
 * References:
 *
 * 1. Chris Doty-Humphrey. PractRand https://pracrand.sourceforge.net/
 * 2. Blackman D., Vigna S. A New Test for Hamming-Weight Dependencies //
 *    ACM Trans. Model. Comput. Simul. 2022. V. 32, N. 3, Article 19
 *    https://doi.org/10.1145/3527582
 */
TestResults hamming_ot_test(GeneratorState *obj, const HammingOtOptions *opts)
{
    // Our custom table of hw->code table for 32-bit words
    double code_to_prob[4];
    const uint8_t *hw_to_code = hamming_ot_fill_hw_tables(obj, opts, code_to_prob);
    // Parameters for 18-bit tuple with 2-bit digits
    static const unsigned int code_nbits = 2, tuple_size = 9;
    const uint64_t tuple_mask = (1ull << code_nbits * tuple_size) - 1;
    //
    HammingTuplesTable table;
    HammingTuplesTable_init(&table, code_nbits, tuple_size, code_to_prob);

    uint64_t tuple = 0; // 9 4-bit Hamming weights + 1 extra Hamming weight
    uint8_t cur_weight; // Current Hamming weight
    unsigned long long ntuples = hamming_ot_nbytes_to_ntuples(opts->nbytes,
        obj->gi->nbits, opts->mode);
    hamming_ot_test_print_info(obj, opts, ntuples);
    obj->intf->printf("  Used probabilities for codes:\n");
    for (int i = 0; i < 4; i++) {
        obj->intf->printf("    p(%d) = %10.8f\n", i, code_to_prob[i]);
    }
    if (opts->mode == HAMMING_OT_VALUES) {
        // Process input as a sequence of 32/64-bit words
        // Pre-fill tuple
        cur_weight = get_uint64_hamming_weight(obj->gi->get_bits(obj->state));
        for (unsigned int i = 0; i < tuple_size; i++) {
            tuple = ((tuple << code_nbits) | hw_to_code[cur_weight]) & tuple_mask;
            cur_weight = get_uint64_hamming_weight(obj->gi->get_bits(obj->state));
        }
        // Generate other overlapping tuples
        for (unsigned long long i = 0; i < ntuples; i++) {
            // Process current tuple
            table.tuples[tuple].count++;
            // Update tuple
            tuple = ((tuple << code_nbits) | hw_to_code[cur_weight]) & tuple_mask;
            cur_weight = get_uint64_hamming_weight(obj->gi->get_bits(obj->state));
        }
    } else {
        ByteStreamGenerator bs;
        if (opts->mode == HAMMING_OT_BYTES) {
            ByteStreamGenerator_init(&bs, obj, USE_BITS_ALL);
        } else if (opts->mode == HAMMING_OT_BYTES_LOW8) {
            ByteStreamGenerator_init(&bs, obj, USE_BITS_LOW8);
        } else if (opts->mode == HAMMING_OT_BYTES_LOW1) {
            ByteStreamGenerator_init(&bs, obj, USE_BITS_LOW1);
        } else {
            fprintf(stderr, "Internal error");
            exit(1);
        }
        // Pre-fill tuple
        cur_weight = get_byte_hamming_weight(bs.get_byte(&bs));
        for (unsigned int i = 0; i < tuple_size; i++) {
            tuple = ((tuple << code_nbits) | hw_to_code[cur_weight]) & tuple_mask;
            cur_weight = get_byte_hamming_weight(bs.get_byte(&bs));
        }
        // Generate other overlapping tuples
        for (unsigned long long i = 0; i < ntuples; i++) {
            // Process current tuple
            table.tuples[tuple].count++;
            // Update tuple
            tuple = ((tuple << code_nbits) | hw_to_code[cur_weight]) & tuple_mask;
            cur_weight = get_byte_hamming_weight(bs.get_byte(&bs));
        }
    }
    // Convert tuples counters to the test results (p-value etc.)
    obj->intf->printf("   Number of tuples types: %llu\n",
        (unsigned long long) table.len);
    TestResults res = HammingTuplesTable_get_results(&table);
    if (opts->mode == HAMMING_OT_BYTES_LOW1) {
        res.penalty = PENALTY_HAMMING_LOW1;
    }
    HammingTuplesTable_print_reduced_info(&table, obj->intf);
    obj->intf->printf("  zemp = %g, p = %g\n", res.x, res.p);
    obj->intf->printf("\n");
    HammingTuplesTable_destruct(&table);
    return res;
}


/**
 * @brief Fill tables for conversion of Hamming weights to codes; and
 * codes - to probabilities.
 */
static void hamming_ot_long_fill_hw_tables(unsigned short *hw_to_code,
    double *code_to_prob, unsigned int bits_per_word)
{
    const unsigned int nweights = bits_per_word + 1;
    if (bits_per_word == 128) {
        // 0:59 | 60:64 | 65:68 | 69:128 
        for (int i = 0;  i <= 59; i++)  hw_to_code[i] = 0;
        for (int i = 60; i <= 64; i++)  hw_to_code[i] = 1;
        for (int i = 65; i <= 68; i++)  hw_to_code[i] = 2;
        for (int i = 69; i <= 128; i++) hw_to_code[i] = 3;
    } else if (bits_per_word == 256) {
        // 0:122 | 123:127 | 128:133 | 134:256
        for (int i = 0;   i <= 122; i++) hw_to_code[i] = 0;
        for (int i = 123; i <= 127; i++) hw_to_code[i] = 1;
        for (int i = 128; i <= 133; i++) hw_to_code[i] = 2;
        for (int i = 134; i <= 256; i++) hw_to_code[i] = 3;
    } else if (bits_per_word == 512) {
        // 0:247 | 248:255 | 256:264 | 265:512 
        for (int i = 0;   i <= 247; i++) hw_to_code[i] = 0;
        for (int i = 248; i <= 255; i++) hw_to_code[i] = 1;
        for (int i = 256; i <= 264; i++) hw_to_code[i] = 2;
        for (int i = 265; i <= 512; i++) hw_to_code[i] = 3;
    } else if (bits_per_word == 1024) {
        // 0:500 | 501:511 | 512:523 | 524:1024 
        for (int i = 0;   i <= 500; i++)  hw_to_code[i] = 0;
        for (int i = 501; i <= 511; i++)  hw_to_code[i] = 1;
        for (int i = 512; i <= 523; i++)  hw_to_code[i] = 2;
        for (int i = 524; i <= 1024; i++) hw_to_code[i] = 3;
    } else {
        // Unknown word size: do something that will cause failure
        for (unsigned int i = 0; i < nweights; i++) {
            hw_to_code[0] = 0;
        }
    }
    // Calculate probabilities for codes using p.d.f.
    // for binomial distribution
    for (int i = 0; i < 4; i++) {
        code_to_prob[i] = 0.0;
    }
    for (unsigned int i = 0; i < nweights; i++) {
        code_to_prob[hw_to_code[i]] += sr_binomial_pdf(i, nweights - 1, 0.5);
    }
}


static inline unsigned int get_wlong_hamming_weight(GeneratorState *obj,
    unsigned int values_per_word)
{
    unsigned int hw = 0;
    for (unsigned int i = 0; i < values_per_word; i++) {
        hw += get_uint64_hamming_weight(obj->gi->get_bits(obj->state));
    }
    return hw;
}

/**
 * @brief This version of `hamming_ot_test` tries to find longer-range
 * correlations by computation of Hamming weights for 256-bit words.
 * @details It can be considered as a modification of DC6-9x1Bytes-1 test
 * from PractRand by Chris Doty-Humphrey. But it also resembles BCFN test
 * from the same program and z9 test from gjrand by G. Jones.
 *
 * Detects additive/subtractive lagged Fibonacci with small lags; its
 * strong side is detection or RANROT32 generator: it is an additive
 * lagged Fibonacci PRNG that uses rotations to bypass birthday spacings
 * and gap tests.
 * 
 */
TestResults hamming_ot_long_test(GeneratorState *obj, const HammingOtLongOptions *opts)
{
    const unsigned int bits_per_word = opts->wordsize;
    double code_to_prob[4];
    unsigned short *hw_to_code = calloc(bits_per_word + 1, sizeof(unsigned short));
    ASSERT_MALLOC_PTR(hw_to_code, "hamming_ot_long_test")
    hamming_ot_long_fill_hw_tables(hw_to_code, code_to_prob, bits_per_word);
    // Parameters for 18-bit tuple with 2-bit digits
    static const unsigned int code_nbits = 2, tuple_size = 9;
    const uint64_t tuple_mask = (1ull << code_nbits * tuple_size) - 1;
    //
    HammingTuplesTable table;
    HammingTuplesTable_init(&table, code_nbits, tuple_size, code_to_prob);

    uint64_t tuple = 0; // 9 4-bit Hamming weights + 1 extra Hamming weight
    unsigned int cur_weight; // Current Hamming weight
    unsigned int values_per_word = bits_per_word / obj->gi->nbits;
    unsigned long long ntuples = opts->nvalues / values_per_word;
    obj->intf->printf("Hamming weights based test (overlapping tuples), long version\n");
    obj->intf->printf("  Sample size, values:     %llu (2^%.2f or 10^%.2f)\n",
        opts->nvalues, sr_log2((double) opts->nvalues), log10((double) opts->nvalues));
    obj->intf->printf("  Word size, bits:         %u\n", bits_per_word);
    obj->intf->printf("  Used probabilities for codes:\n");
    for (int i = 0; i < 4; i++) {
        obj->intf->printf("    p(%d) = %10.8f\n", i, code_to_prob[i]);
    }
    // Process input as a sequence of 256-bit words
    // Pre-fill tuple
    cur_weight = get_wlong_hamming_weight(obj, values_per_word);
    for (unsigned int i = 0; i < tuple_size; i++) {
        tuple = ((tuple << code_nbits) | hw_to_code[cur_weight]) & tuple_mask;
        cur_weight = get_wlong_hamming_weight(obj, values_per_word);
    }
    // Generate other overlapping tuples
    for (unsigned long long i = 0; i < ntuples; i++) {
        // Process current tuple
        table.tuples[tuple].count++;
        // Update tuple
        tuple = ((tuple << code_nbits) | hw_to_code[cur_weight]) & tuple_mask;
        cur_weight = get_wlong_hamming_weight(obj, values_per_word);
    }
    // Convert tuples counters to the test results (p-value etc.)
    obj->intf->printf("   Number of tuples types: %llu\n",
        (unsigned long long) table.len);
    TestResults res = HammingTuplesTable_get_results(&table);
    HammingTuplesTable_print_reduced_info(&table, obj->intf);
    obj->intf->printf("  zemp = %g, p = %g\n", res.x, res.p);
    obj->intf->printf("\n");
    HammingTuplesTable_destruct(&table);
    free(hw_to_code);
    return res;
}

/////////////////////////////////////////////
///// hamming_distr test implementation /////
/////////////////////////////////////////////

double hamming_distr_calc_zemp(const unsigned long long *o, size_t nbits)
{
    double chi2emp = 0.0;
    unsigned long long npoints = 0;
    unsigned long df = 0;
    for (size_t i = 0; i < nbits; i++) {
        npoints += o[i];
    }
    double *p = calloc(nbits + 1, sizeof(double));
    ASSERT_MALLOC_PTR(p, "hamming_distr_calc_zemp")
    sr_binomial_pdf_all(p, (unsigned long) nbits, 0.5);
    for (size_t i = 0; i <= nbits; i++) {
        const double e_i = (double) npoints * p[i];
        if (e_i > 25.0) {
            chi2emp += calc_chi2emp_term(o[i], e_i);
            df++;
        }
    }
    free(p);
    return sr_chi2_to_stdnorm_approx(chi2emp, df);
}

/**
 * @brief Buffer for accumulation of pseudorandom values and their
 * Hamming weights.
 */
typedef struct {
    uint64_t *x; ///< Pointer to the array of values
    int *hw; ///< Pointer to the array of Hamming weights
    size_t len;
} HammingDistrBuffer;


void HammingDistrBuffer_init(HammingDistrBuffer *obj, size_t len)
{
    obj->x = calloc(len, sizeof(uint64_t));
    ASSERT_MALLOC_PTR(obj->x, "HammingDistrBuffer_init")
    obj->hw = calloc(len, sizeof(int));
    ASSERT_MALLOC_PTR(obj->hw, "HammingDistrBuffer_init")
    obj->len = len;
}

void HammingDistrBuffer_destruct(HammingDistrBuffer *obj)
{
    free(obj->x);
    free(obj->hw);
}


/**
 * @brief Keeps empirical frequencies (histograms), empirical random values
 * obtained from the chi2 criterion and the corresponding p-values for the
 * `hamming_distr` statistical test.
 */
typedef struct {
    unsigned long long *o; ///< Frequencies for Hamming weights of blocks.
    unsigned long long *o_xor; ///< Frequencies for Hamming weights of blocks pairwise XORs.
    size_t nbits; ///< Number of bits in the block.
    double z; ///< chi2 test result (standard normal distribution) for `o`.
    double p; ///< p-value obtained from `z`.
    double z_xor; ///< chi2 test result (standard normal distribution) for `o_xor`.
    double p_xor; ///< p-value obtained from `p_xor`.
} HammingDistrHist;

/**
 * @brief Initializes the HammingDistrHist struct.
 * @param obj    Pointer to the structure to be initialized.
 * @param nbits  Number of bits per block.
 * @memberof HammingDistrHist
 */
static void HammingDistrHist_init(HammingDistrHist *obj, size_t nbits)
{
    obj->o     = calloc(nbits + 1, sizeof(unsigned long long));
    obj->o_xor = calloc(nbits + 1, sizeof(unsigned long long));
    obj->nbits = nbits;
    obj->z = NAN;     obj->p = NAN;
    obj->z_xor = NAN; obj->p_xor = NAN;
}

/**
 * @brief Calculate all statistics for histograms/frequencies kept
 * inside the structure.
 * @memberof HammingDistrHist
 */
static void HammingDistrHist_calc_stats(HammingDistrHist *obj)
{
    obj->z = hamming_distr_calc_zemp(obj->o, obj->nbits);
    obj->p = sr_stdnorm_pvalue(obj->z);
    obj->z_xor = hamming_distr_calc_zemp(obj->o_xor, obj->nbits);
    obj->p_xor = sr_stdnorm_pvalue(obj->z_xor);
}


static void HammingDistrHist_destruct(HammingDistrHist *obj)
{
    free(obj->o); obj->o = NULL;
    free(obj->o_xor); obj->o_xor = NULL;
}


static inline void calc_block_hw_sums(unsigned long long *hw_freq,
    const int *hw_vals, size_t block_len, size_t total_len)
{
    for (size_t i = 0; i < total_len; i += block_len) {
        int hw_sum = 0;
        for (size_t j = 0; j < block_len; j++) {
            hw_sum += hw_vals[i + j];
        }
        hw_freq[hw_sum]++;
    }
}

static inline void calc_block_hw_xorsums(unsigned long long *hw_freq,
    const uint64_t *x, size_t block_len, size_t total_len)
{
    for (size_t i = 0; i < total_len; i += block_len * 2) {
        int hw_xorsum = 0;
        for (size_t j = 0; j < block_len; j++) {
            const uint64_t xored = x[i + j] ^ x[i + j + block_len];
            hw_xorsum += get_uint64_hamming_weight(xored);
        }
        hw_freq[hw_xorsum]++;
    }
}


static inline void
HammingDistrHistArray_process_block(HammingDistrHist *h, size_t nlevels,
    const HammingDistrBuffer *buf)
{
    // 1-value blocks
    for (size_t j = 0; j < buf->len; j += 2) {
        h[0].o[buf->hw[j]]++; h[0].o[buf->hw[j + 1]]++;
        h[0].o_xor[get_uint64_hamming_weight(buf->x[j] ^ buf->x[j + 1])]++;
    }
    // 2, 4, 8, 16 - value blocks
    for (size_t j = 1; j < nlevels; j++) {
        calc_block_hw_sums(h[j].o,        buf->hw, 1 << j, buf->len);
        calc_block_hw_xorsums(h[j].o_xor, buf->x,  1 << j, buf->len);
    }
}


static double
HammingDistrHistArray_calc_stats(HammingDistrHist *h,
    unsigned int nlevels, size_t nbits, const CallerAPI *intf)
{
    double zabs_max = -1.0;
    intf->printf("    %8s | %8s %10s | %8s %10s\n",
        "bits", "z", "p", "z_xor", "p_xor");
    for (unsigned int i = 0; i < nlevels; i++) {
        HammingDistrHist_calc_stats(&h[i]);
        intf->printf("    %8d | %8.3f %10.3g | %8.3f %10.3g\n",
            (int) ((1ULL << i) * nbits), h[i].z, h[i].p, h[i].z_xor, h[i].p_xor);
        const double zabs = fabs(h[i].z), zabs_xor = fabs(h[i].z_xor);
        if (zabs > zabs_max)     { zabs_max = zabs; }
        if (zabs_xor > zabs_max) { zabs_max = zabs_xor; }
    }
    return zabs_max;
}

static TestResults
hamming_distr_test_calc_stats(GeneratorState *obj, const HammingDistrOptions *opts,
    HammingDistrHist *h, HammingDistrHist *h_low1)
{
    const size_t nbits = obj->gi->nbits;
    // Statistics for all bits
    obj->intf->printf("  Blocks analysis results (all bits)\n");
    const double zabs_all = HammingDistrHistArray_calc_stats(h, opts->nlevels, nbits, obj->intf);
    const double p_all = sr_geom_cdf(
        (unsigned long) (2 * opts->nlevels),
        sr_halfnormal_pvalue(zabs_all)
    );
    obj->intf->printf("  All bits: z = %7.3f, p = %.3g\n", zabs_all, p_all);
    // Statistics for the lowest bits
    obj->intf->printf("  Blocks analysis results (the lowest bits only)\n");
    const double zabs_low1 = HammingDistrHistArray_calc_stats(h_low1, opts->nlevels, nbits, obj->intf);
    const double p_low1 = sr_geom_cdf(
        (unsigned long) (2 * opts->nlevels),
        sr_halfnormal_pvalue(zabs_low1)
    );
    obj->intf->printf("  The lowest bits: z = %7.3f, p = %.3g\n", zabs_low1, p_low1);
    // The final statistics
    TestResults ans = TestResults_create("hamming_distr");
    ans.x = (zabs_all > zabs_low1) ? zabs_all : zabs_low1;
    ans.penalty = (get_pvalue_category(p_all) == PVALUE_FAILED) ?
        PENALTY_HAMMING_DISTR : PENALTY_HAMMING_LOW1;
    TestResults_set_pmin_ntests(&ans,
        (unsigned long) (4 * opts->nlevels),
        sr_halfnormal_pvalue(ans.x)
    );
    obj->intf->printf("  Final: z = %7.3f, p = %.3g\n", ans.x, ans.p);
    return ans;
}

/**
 * @brief This test computes Hamming weight for bit blocks of a pseudorandom
 * sequence and compares histograms (empirical distributions) with theoretical
 * ones.
 * @details Two histograms (empirical distributions) are constructed:
 *
 * 1. Histogram of Hamming weights of values.
 * 2. Histogram of XORed Hamming weights of values. I.e. Hamming weights of
 *    `x1 ^ x2`, `x3 ^ x4`, `x5 ^ x6` are processed.
 *
 * The x values are bit blocks, i.e. 1, 2, 4 or 8 concatenated pseudorandom
 * values.
 *
 * It also contains a subtest that is applied only to the sequence assembled
 * from the lowest bits of the PRNG outputs. It can detect the weak lowest bit
 * in the `swbw`, `tf0_64` and `sirius64_bad` generators.
 *
 * The variant 2 (XORed) allows to catch 32-bit LCGs such as `lcg69069` or
 * `randu`; also detects SplitMix with some bad gammas such as 1. The idea of
 * the test is taken from avalanche effect estimation methods. Probably this
 * test may be extended by XORing more distant values.
 *
 * It seems that this test can detect PRNG that exceeded its period during
 * the testing (e.g. `splitmix32`). The test also detects some LFSRs with
 * small sparse matrices (such as SHR3, XSH, xorshift128, lrnd64_255) and
 * some obsolete combined generators such as SuperDuper73.
 *
 * About penalties for the test failure:
 *
 * - `PENALTY_HAMMING_LOW1` penalty only the lowest bits subtest failed.
 * - `PENALTY_HAMMING_OT` penalty if the subtest for all bits failed.
 */
TestResults hamming_distr_test(GeneratorState *obj, const HammingDistrOptions *opts)
{
    size_t nbits = obj->gi->nbits;
    obj->intf->printf("Hamming weights distribution test (histogram)\n");
    if (opts->nlevels < 1) {
        const TestResults ans = TestResults_create("hamming_distr");
        obj->intf->printf("  Invalid nlevels value\n");
        return ans;
    }
    size_t block_len = 1UL << opts->nlevels;
    HammingDistrHist *h = calloc(opts->nlevels, sizeof(HammingDistrHist));
    ASSERT_MALLOC_PTR(h, "hamming_distr_test")
    HammingDistrHist *h_low1 = calloc(opts->nlevels, sizeof(HammingDistrHist));
    ASSERT_MALLOC_PTR(h_low1, "hamming_distr_test")
    HammingDistrBuffer buf;
    HammingDistrBuffer_init(&buf, block_len);
    HammingDistrBuffer buf_low1;
    HammingDistrBuffer_init(&buf_low1, block_len);
    for (unsigned int i = 0; i < opts->nlevels; i++) {
        HammingDistrHist_init(&h[i], nbits << i);
        HammingDistrHist_init(&h_low1[i], nbits << i);
    }
    obj->intf->printf("  Sample size, values:     %llu (2^%.2f or 10^%.2f)\n",
        opts->nvalues, sr_log2((double) opts->nvalues), log10((double) opts->nvalues));
    uint64_t mask = (nbits == 64) ? 0xFFFFFFFFFFFFFFFF : ((1ull << nbits) - 1);
    uint64_t not_mask = ~mask;
    uint64_t bad_or = 0;

    {
        unsigned long block_pos = 0;
        unsigned long block_low1_pos = 0;
        unsigned long u_low1_pos = 0;
        uint64_t u_low1 = 0;
        for (unsigned long long i = 0; i < opts->nvalues; i++) {
            // Generate and process the value
            const uint64_t u = obj->gi->get_bits(obj->state);
            buf.x[block_pos] = u & mask;
            bad_or |= u & not_mask;
            buf.hw[block_pos] = get_uint64_hamming_weight(buf.x[block_pos]);
            block_pos++;
            // Collect the lowest bits
            u_low1 = (u_low1 << 1) | (u & 0x1);
            if (++u_low1_pos == nbits) {
                buf_low1.x[block_low1_pos] = u_low1;
                buf_low1.hw[block_low1_pos] = get_uint64_hamming_weight(u_low1);
                block_low1_pos++;
                u_low1 = 0;
                u_low1_pos = 0;
            }
            // Accumulate statistics            
            if (block_pos == block_len) {
                HammingDistrHistArray_process_block(h, opts->nlevels, &buf);
                block_pos = 0;
            }
            if (block_low1_pos == block_len) {
                HammingDistrHistArray_process_block(h_low1, opts->nlevels, &buf_low1);
                block_low1_pos = 0;
            }
        }
    }

    if (bad_or != 0) {
        obj->intf->printf("  Warning: generator output size exceeds its declared size\n");
    }
    const TestResults ans = hamming_distr_test_calc_stats(obj, opts, h, h_low1);
    for (unsigned int i = 0; i < opts->nlevels; i++) {
        HammingDistrHist_destruct(&h[i]);
        HammingDistrHist_destruct(&h_low1[i]);
    }   
    free(h);
    free(h_low1);
    HammingDistrBuffer_destruct(&buf);
    HammingDistrBuffer_destruct(&buf_low1);
    return ans;
}

///////////////////////////////////////////////
///// Interfaces (wrappers) for batteries /////
///////////////////////////////////////////////

TestResults hamming_ot_test_wrap(GeneratorState *obj, const void *udata)
{
    return hamming_ot_test(obj, udata);
}

TestResults hamming_ot_long_test_wrap(GeneratorState *obj, const void *udata)
{
    return hamming_ot_long_test(obj, udata);
}

TestResults hamming_distr_test_wrap(GeneratorState *obj, const void *udata)
{
    return hamming_distr_test(obj, udata);
}


