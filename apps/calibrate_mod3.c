/**
 * @file calibrate_mod3.c
 * @brief Generate an empirical distribution for mod3 test using
 * Monte-Carlo method and CSPRNGs.
 * @details Two runs of the mod3 test with AES-NI was made.
 *
 * - `psi2_9`:  N = 1000, mu=0.046, s=1.435
 * - `dpsi2_9`: N = 1000, mu=0.042, s=1.013
 *
 * @copyright
 * (c) 2024-2026 Alexey L. Voskov, Lomonosov Moscow State University.
 * alvoskov@gmail.com
 *
 * This software is licensed under the MIT license.
 */
#include "smokerand_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>


static double *calc_mod3_vector(GeneratorState *obj, size_t nvalues)
{
    static const Mod3Options mod3_opts = // Settings from the `brief` battery
        {.nvalues = 1ull << 26, .tuple_size = 9};
    double *mod3_vec = calloc(nvalues, sizeof(double));
    clock_t tic = clock();
    for (size_t i = 0; i < nvalues; i++) {
        TestResults res = mod3_test(obj, &mod3_opts);
        const clock_t toc = clock();
        if (toc - tic > CLOCKS_PER_SEC) {
            printf("%ld of %ld: %g\n", (long) (i + 1), (long) nvalues, res.x);
            tic = toc;
        }
        mod3_vec[i] = res.x;
    }
    return mod3_vec;
}

static int printf_null(const char *format, ...)
{
    (void) format;
    return 0;
}


int main()
{
    CallerAPI intf = CallerAPI_init();
    intf.printf = printf_null;
    GeneratorModule mod = GeneratorModule_load("generators/aes128.dll", &intf);
    if (!mod.valid) {
        CallerAPI_free();
        return 1;
    }
    GeneratorInfo *gi = &mod.gen;
    printf("Generator name:    %s\n", gi->name);
    printf("Output size, bits: %d\n", gi->nbits);
    // Calculate a vector of linear complexities
    size_t nvalues = 1000;
    GeneratorState obj = GeneratorState_create(gi, &intf);
    double *mod3_vec = calc_mod3_vector(&obj, nvalues);
    GeneratorState_destruct(&obj);
    GeneratorModule_unload(&mod);
    CallerAPI_free();
    // Write results to the file
    FILE *fp = fopen("mod3.m", "w");
    if (fp == NULL) {
        fprintf(stderr, "Cannot open output file 'mod3.m'\n");
        return 1;
    }
    for (size_t i = 0; i < nvalues; i++) {
        if (i % 5 == 0) {
            fprintf(fp, "\n");
        }
        fprintf(fp, "%g, ", mod3_vec[i]);
    }
    fclose(fp);
    free(mod3_vec);
    return 0;
}
