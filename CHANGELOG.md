# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)

## [0.54] 2026-12-??

### Added

- `mod3` test: the `tuple_size` parameter was added, in earlier SmokeRand
  versions it was just fixed to 9.
- `tf0mwc32` and `tf0mwc64` combined generators that are easy to memorize.
- `apps/calibrate_mod3.c` program that allows to check the mean value and
  standard deviations of the output statistic of the `mod3` test.

### Changed

- `hamming_ot` tests are now using more accurate formula for "monkey test"
  part, they don't need Monte Carlo calibration for large samples now.
  The samples for `hamming_ot_values` in the `brief` battery are now made
  larger.
- `hamming_ot` test: weights conversion table for 8-bit values is changed
  from PractRand to the custom one. It allows to get rid of Monte Carlo
  calibration. It became more sensitive to `swbw`, sensitivity to
  `xorshift32` and `xorshift64` is comparable to the old one.

### Bugfix

- Refinement of statistics for the `mod3` test.
- man page: updated birthday spacings test options in the `.cfg` file example.
- `hamming_distr` sample size in `brief` battery increased to prevent NAN
  values fo the lowest bit processing part.


## [0.53] 2026-11-25

### Added

- `mwc64_2p58` generator: better documentation.
- `mwc64k2a2`, `mwc128_x32`, `mwc59`, `sirius128` generators.
- `xoshiro256pp_mod` generator: slightly faster version of `xoroshiro256pp`
  designed by [andanteyk](https://github.com/andanteyk)
- `all_pairs` flag for the birthday spacings test, allows to select between
  DIEHARD (`all_pairs=0`) and Klykova-2002 (`all_pairs=1`) statistics.
  The default one is the `all_pairs=0` (DIEHARD) variant, but Klykova-2002 is
  slightly less biased. Thanks to matx-phillip for the interesting
  [bugreport](https://github.com/alvoskov/SmokeRand/issues/34).

### Changed

- Improved documentation on birthday spacings and maxoft tests in the
  [tests documentation](docs/tests.md) file.

### Bugfix

- Forgotten `mwc64k3a3` source code was added.
- `lcg_hp48`: bugs in seeding fixed, now it is also cross-platform.
- `expand_seed64_to_u64`: filled array of 64-bit unsigned integers with
  32-bit outputs, now fills with 64-bit integers.
- Built-in version info was fixed.
- Some doxygen documentation corrections for `rwc16446` and `rwc4157`.
- `swb53dec`: bug in the engine (also an internal self-test was added).
- `gap16_count0` test: wrong computation of the `[X; 0; X]` gap frequency
  was fixed (problems with in the `last0_pos` index `gap16_count0_mainloop`
  function; it caused doubled frequencies of the `[X; 0; X]` gaps among
  the `[X; Y; X]` gap).

## [0.52] 2026-10-15

### Added

- gap test now checks individual frequencies too, i.e. compares distritutions
  for each `|Oi - Ei|/Ei**0.5` with the theoretical one. It improves its 
  sensitivity to the additive/subtractive lagged Fibonacci PRNGs and SWB
  (subtract-with-borrow) PRNGs.
- `arata`, `mwc64k3a3` and `mwc64k3a3eq` generators.
- `lcg_hp48` and `mwc_decim` decimal generators.

### Bugfix

- Threads abstraction layer refinement (some subtle data races and pthreads
  mutexes double initialization problem fixed).
- Lua scripts for Ninja/Watcom generation: an issue with the absent/misspelled
  `src/lfsr_period_factors.c` was fixed.

## [0.51] 2026-09-14

### Added

- `lfsr_bm` battery that uses Berlekamp-Massey algorithm to restore the
  characteristic polynomial. Can work with PRNGs with circle buffers/pointers
  etc. (e.g. `lrnd64_255`, `tt800`, `well1024a` etc), can use `stdin`/`stdout`
  interface. Cannot work if nonlinear scramblers are present. This battery
  also supports PRNGs based on Mersenne primes.
- `full` battery: new modifications of the birthday spacings test with expected
  number collison of 256. They are rather fast but allow to catch `grube_mrg2`
  generator.
- birthday spacings test: `lambda` (expected number of collisions) can be now
  set by a user.
- gap test: now it simultaneously applied to the lowest and highest bits,
  it is equivalent to the subtests: for raw values and for values with reversed
  bits order. Useful for `gap_inv8` test for a simplified version of Sirius64
  (with an extra round without shift).
- `hamming_distr` test now contains subtests for the lowest bit. Useful for
  catching flaws in `tf0_64`, `swbw`, `sirius64_bad`.
- `melg4253` generator was added.
- `swbmwc32`, `swbmwc64`, `swblux64`: simplification of the initialization
  procedure, now it is based on the `expand_seed64_to_u64` function and requires
  only one 64-bit seed per generator.
- `swb64sc`: a new experimental PRNG based on 64-bit subtract-with-borrow
  algorithm with a non-linear output function.
- `swb64dec`: a new experimental PRNG based on 53-bit subtract-with-borrow
  algorithm with decimation.
- `xorrot512` and `xorrot512mrt` experimental PRNGs by A.L. Voskov.
- `yasmarang` generator was added.
- `test_lfsr_period.c`: `xoshiro512++` was added as a test example.
- `include/coredefs.h`: `swb_u64` function wad added to provide a portable and
  reliable support of subtract with borrow for unsigned 64-bit integers.

### Bugfix

- Typo in `kiss93` was fixed (introduced during some recent refactoring).
- Some tables of prime factors in `lfsr_period.c` didn't have `LFSR_EXPS_END`
  terminator (undefined behaviour!)
- `hamming_distr_calc_zemp`: now it takes into account the number of tuples
  with the maximal Hamming weight. May be detectable only for 32-bit tuples.
- `swbmwc64`, `swblux64`: now uses `swb_u64` to prevent rare and subtle errors.
- Build fixes for MSVC and Open Watcom.

### Changes

- Refactoring: more compact assertions for malloc in some places.
- Some improvements in `src/threads_intf.c`: improved error processing and less
  fragile `ThreadObj` methods.
- Refactoring: `m - 1` prime cofactors for `src/lfsr_period.c` are now separated
  into `src/lfsr_period_factors.c` and `include/smokerand/lfsr_period_factors.h`.

## [0.50] 2026-09-01

### Added

- MaxOfT test, it was added to `brief`, `default` and `full` batteries. It is
  fast and catches artefacts in `mrg_denglin_4` and `xorshift128` ignored by
  e.g. birthday spacings test.
- `lfsr` battery: characteristic and jump polynomials are now also printed
  as C99 source code with 64-bit hexadecimal words.
- `lfsr` battery: now 800-bit and 1600-bit generators (e.g. `NOBUF` version
  of TT800 and TT1600) are supported, the factorizations of `2**800 - 1`
  and `2**1600 - 1` were added.
- `chip32` chaotic generator by Tommy Ettinger. Also its `chip8`, `chip16` and
  `chip64` modifications made by A.L. Voskov.
- `fwfarx128ctr` and `fwfarx256ctr` CBPRNG based on an experimental ARX cipher
  by L. Hars and G. Petruska. Parameters were tuned by A.L. Voskov.
- `grube73_mrg3`: a very old (1973) MRG by A. Grube that passes BigCrush. It is
  probably the oldest high-quality non-cryptographic PRNG. Also `grube_mrg2`
  generator that fails 4D birthday spacings test from TestU01 Crush.
- `icg128_p2` (inverse congruential generator with `m=2**128`), returns the
  upper 64 bits.
- New versions of `leptonflurry`.
- `mrg_1597_2`, `mrg_denglin_2` and `mrg_denglin_4` MRG were added. The
  `mrg_denglin_4` is interesting because it fails only MaxOft test in Crush but
  passes `full` SmokeRand battery.
- `romumono` generator was added (https://arxiv.org/abs/2002.11331).
- `sirius64` generator was added (https://github.com/matteo65/Sirius64).
- `poly96` generator was added.
- `tt800` classical LFSR generator. Also `tt1600mrt`, a scrambled version
  of `t1600`, another 64-bit classical LFSR.
- `xoroshiro48w8ppp` was added, `xoroshiro48w16pp` was upgraded to
  `xoroshiro48w16ppp`. These algorithms were developed A.L. Voskov
  as modifications of `xoroshiro` generators family.
- `xorshift7` xorshift-like PRNG (period is `2**256 - 1`) was addded.
- New reference was added to the documentation of Philox and ThreeFry
  generators (https://ia.cr/2025/2161). It is devoted to their cryptanalysis.
- `include/utils.h` with the `expand_seed64_to_u32` and `expand_seed64_to_u64`
  functions for 64-bit seeds expansion to arrays of 32-bit or 64-bit unsigned
  integers.

### Bugfix

- `threads_intf.c`: `CreateThread` is replaced to `_beginthreadex` in Windows
  builds, prevents crashes in Open Watcom V2 and formally required for MSVC.
- `apps/test_base64.c`: `printf` argument type fixed to make some 32-bit
  compilers (e.g. DJGPP) happy.
- Some fixes in `Makefile.gnu` for improvement of DJGPP support.
- `src/cpuinfo.c`, `estimate_cpu_freq` function: fixed a warning in GCC 16.2.0,
  [reported by atoponce](https://github.com/alvoskov/SmokeRand/issues/30).

### Changed

- Default number of threads for 32-bit platforms are increased from 2 to 3
  due to usage of in-place radix sort for 64-bit buffers (was already added
  in previous releases).
- `lfsr` battery now uses jump polynomials to make the period verifier faster.

## [0.49] 2026-08-12

### Added

- `lfsr` battery: a tool for automatic proof of full period for xorshift-like
  generators. Works directly with its compiled implementations, no symbolic
  representation of tested LFSR is needed! Currently the 32, 48, 64, 96, 128,
  160, 192, 256, 320, 512 and 1024 bits of state are supported.
- `find_xorshift_params` executable that searches the `[a,b,c]` triples for
  the xorshift64 generators that give the full 2^64 - 1 period. Essentially
  it reproduces the classical results obtained by G. Marsaglia for xorshift
  PRNGs. It also searches triples for `xorshift32`, `xorshift128`
- `dandelion128`, `dandelion64` and `dandelion32` generators: scrambled LFSRs.
- `tf0_ctr64`, `thurst`, `nasam`, `pelican`, `wanghash64` generators based on
  a scrambled 64-bit counter/"discrete Weyl sequence" and similar to SplitMix.
- `wyranda_par`: a new modification of wyrand that passes the 64-bit
  collision test.
- `wyrand128` and `rapidrand128`: 128-bit versions of wyrand.
- `xorrot32` and `xorrot256`: two extra (and bad) versions with reduced
  periods, needed as test cases for the `lfsr` battery.
- `xorgens256`, `xorgens512`, `xorgens1024` were added: without discrete
  Weyl sequence and ring buffers, mainly for the `lfsr` battery testing.
- `xoshiro512pp` and `xoroshiro64w16++` was added. The `xoroshiro64w16++`
  was designed by A.L. Voskov (shifts tuning).
- `xorrot160` and `xorrot320` generators (designed by A.L. Voskov)
- `xorshift96`, `xorshift160`, `xorshift192` and `xorshift256`: very well
  known classical PRNGs (with triples selected by A.L. Voskov by means of
  SmokeRand tests).

### Bugfix

- `lcg64`: multiplier used `lcg64:steele` was designed for MCG not for LCG.
  It was replaced to the multiplier by the same authors but designed for
  LCGs (sligthly better spectral characteristics)

## [0.48] - 2026-07-26

### Added

- `aesdec2` generator by camel-cdr (Olaf Bernstein), requires AES-NI
   instructions support, the portable version is intentionally omitted.
- `ghsc64`, `ghsc128`, `ghsc256`, `ghsc64_old`, `ghsc64_mod` - GhostScramble
   PRNG family (`ghsc64_mod` modification was suggested by A.L. Voskov).
- `leptonflurry32x1` counter-based PRNG was added.
- `mrsf32` and `mrsf64` chaotic PRNGs were added.
- `konadare192` chaotic PRNG.

### Bugfix

- `mrg32k3a`: renormalization to the [0; 2^{32} - 1] interval was added to
  make the testing more correct (suggested by [S.Vigna](https://github.com/vigna),
  see [this issue](https://github.com/alvoskov/SmokeRand/issues/25)
- `hamming_ot` test family and `hamming_distr` test: improved p-value
  computation formula due to more accurate renormalizaton.

### Changed

- `birthday` battery was renamed to the `coll64dec` battery. Now it is generalized
  to the 64-bit collision test with decimation, this upgrade was suggested
  by S.Vigna, see [this issue](https://github.com/alvoskov/SmokeRand/issues/24).
- Improved sorting algorithms for 64-bit unsigned integers based on MSD
  in-place radix sort (similar to American Flag Sort algorithm)
- Improved p-values computation for `freq` battery and for the `bspace4_8d_dec`,
  `gap16_count0`, `hamming_distr` tests (suggested by S.Vigna, see
  [this issue](https://github.com/alvoskov/SmokeRand/issues/24)

The author would like to acknowledge [S.Vigna](https://github.com/vigna) for
[the productive discussion](https://github.com/alvoskov/SmokeRand/issues/24)
that inspired these modifications.

## [0.47] - 2026-04-15

### Added

- `mwcfp`: a MWC modification with theoretically proven n-dimensional
  equidistribution (by A.L. Voskov)
- `mwc2110_u64`, `mwc4159_u64`, `rwc4157`, `rwc16446` custom MWC generators
  by A.L. Voskov (with Primo 4.3.3 certificates in the `misc` directory).
- `mwc8222_v2`: another modification of MWC8222 with proven n-dimensional
  equidistribution but without `0xFFFFFFFF` in the output at all
  (the algorithm was designed by G. Marsaglia)
- `w1rand` new PRNG from wyrand author.
- `wyrand`: some newer versions with other constants.
- SmokeRand version is now printed in the report.

### Changed

- Better multipliers for `lcg127prime` and `lcg128prime`.

### Bugfix

- Correct processing of command line arguments with omitted battery name,
  e.g. `smokerand generators/kiss99.so --threads` for `default` battery.

## [0.46] - 2026-03-22

### Added

- uint31 filter for analysis of 31-bit generators such as `minstd` and
  `ranecu`. This filter adds a high-quality pseudorandom bit to the end.
  The `mwc64x_u31` generator was added for its verification.
- uint63 filter for analysis of 63-bit generators was added.
- `ara64`, `arx32`, `arx64` generators.
- `combmrg96` generator.
- `kiss03` and `kiss03_64` generators.
- `kiss32rot` and `kiss64rot` generators: modifications of KISS99/03 generators
  made by A.L.Voskov (the use xorrot instead of xorshift and apply a rotation
  to the LCG in the output function).
- `lcg61prime`, `lcg127prime`, `lcg128prime` generators.
- `mad0` generator.
- "Mother-of-all" family (`mall16ex`, `mall32`, `mall64`) was added.
  `ex` and `64` modifications were made by A.L. Voskov.
- `mwc192` and `mwc256` generators (suggested by Scott Baker)
- pqrng family (`pqrng32`, `pqrng64`, `pqrng128`) by Karl-Uwe Frank was added;
  They are based on T-functions with proven periods by V. S. Anachin.
- `ran2`, `ranecu`, `lcg61prime`, `lcg64bd` generators.
- `romuduojrw` generator (RomuDuoJr generator with a counter; modification was
  made by A.L. Voskov.
- `rwc32`, `rwc32u48`, `rwc32sm`, `rwc64`, `rwc64large` generators.
- `rwc32_nt32`: a version of the `rwc32` generator for 80386 and wasm, i.e.
  Open Watcom assembler.
- `swblux64` generator (64-bit SWB with different luxury levels)
- TF0 family (`tf0_32`, `tf0_32sc2`, `tf0_64`, `tf0_64sc`, `tf0_64sc2`,
  `tf0_128` was added (based on an invertible mapping by Klimov and Shamir
  with the maximal period, uses T-functions). They were tuned by A.L. Voskov
  to improve the statistical quality.
- `tf0duper32` and `tf0duper64` generators were added (designed by A.L. Voskov)
  They resemble SuperDuper but use the "crazy T-function" TF0 instead of LCG
  and xorrot instead of xorshift and equipped with a simple scrambler.
- `xorrot` PRNG family was added (designed by A.L. Voskov), also `lfsr`
  Python 3.x scripts for its construction were added into the `misc` directory.
  They use `sympy` and `galois` libraries.

### Changed

- `aes128.c` bibliography is extended by the reference to the article by
  Hellekalek P., Wegenkittl S. (2003) devoted to usage of AES for Monte-Carlo
  simulation.
- `sezgin63.c`: both 32-bit and 63-bit outputs are supported. The 63-bit mode
  is useful for testing the `uint63` filter.
- `speck128.c`: output of scalar/portable and vectorized/AVX2 versions are
  now identical.
- `pcg32` and `pcg64_64`: random odd increment (by Scott Baker)
- Generator name is printed in the report even if the filter is applied: e.g.
  it is `Interleaved:SplitMix` instead of `Interleaved`.
- `collover2_20d` and `collover2_20d_high` tests were added to the `default`.
  and `full` batteries to catch the `swblux64` generator at `--param=2`.
- `collover3_13d` and `collover3_13d_high` tests were added to the `full`
  battery.

### Bugfix

- `-fno-tree-slp-vectorize` key in Makefile.gnu was added for all PRNG plugins
  to prevent performance degradation in GCC 15.2 with the `-O3` optimization
  settings due to excessive code vectorization.
- `kiss96.c`: fixed typos in the MWC part (they were present in both Marsaglia
  FORTRAN version and its port in TestU01)
- `gmwc128.c`: wrong parameters in the Doxygen documentation were fixed.
- `xoshiro128pp_nt32`: bugfix inside the internal self-test.

## [0.45] - 2026-01-10

### Added

- `arxfw8`, `arxfw8ex`, `arxfw8ex2`, `arxfw8ex3`, `arxfw16`, `arxfw16ex2`, `arxfw32`,
  `arxfw64` nonlinear generators with linear parts.
- `biski32` and `biski64` modifications with improved shifts (cease to fail Hamming
  weights based test).
- `mrc16`, `mrc32`, `mrc64` generators.
- `xkiss32_rot_aox`, `xoroshiro64aox`, `xoshiro128aox` generators that don't
  use integers overflows; may be easy to port to Modula-2 and Oberon programming
  languages.
- `xorrot32` generator: designed as a part of `xkiss32_rot_aox` generator.
- `zibri128`, `zibri128ex`, `zibri192`, `zibri192ex` generators.
- `prvhash16cw` algorithm.
- `rdrand` algorithm (direct access to the x86 RDRAND, based on the code
  by Scott Miller)
- Internal self-tests for `gjrand8` and `gjrand16`.
- `-D__USE_MINGW_ANSI_STDIO` flag for older versions of MinGW.
- Preliminary aarch64 support.
- `stdoutfl` and `stdoutflx` outputs: double precision numbers output in the
  human-readable format. May be useful for e.g. exporting of cryptographic 
  generators output to Python, Octave etc.
- `--version` command line key.
- `bin/sr_speed` executable for comparison of several PRNG performance.
- `bin/test_syscrypto` executable that applies statistical test to the
  system-level (OS) CSPRNG such as `/dev/urandom`.

### Changed

- Improved initialization procedures for `a5rand`, `komirand`, `prvhash` PRNGs
  families (recommended by their author, A.Vaneev)
- Fixed `-Wconversion` warnings for GCC 6-9.
- `pthread_t` is now not assumed to be integer (was bad for `pthread-win32`)
- Bugfix: `inttypes.h` is excluded from PRNG plugins (may not present in
  freestanding environments)
- Bugfix: improved protection from infinite cycles in the gap test. See
  `loop_antigap_w64` and `loop_7fff_w64` generators: they are test that are
  designed to provoke such infinite loops.
- Custom DLL entry for MSYS added into `apidefs.h`.
- Some code cleanup.

## [0.44] - 2025-12-15

### Added

- `a5rand`, `a5rand32`, `a5rand32w`, `a5randw` algorithms.
- `komirand`, `komirand16`, `komirand16w`, `komirand32`, `komirand32w`,
  `komirandw` algorithms.
- `prvhash12c`, `prvhash12cw`, `prvhash16c`, `prvhash64c`, `prchash64cw` algorithms.
- `xoshiro256p`, `xoshiro256pp`, `xoshiro256stst` algorithms.

### Changed

- [Changelog](CHANGELOG.md) is in the separate file now.
- [Pseudorandom number generators tests results](docs/results.md) is in the
  separate file now.
- [Readme](README.md) is separated into several files, they are in the `docs/`
  directory now.
- Bugfix with GCC 14-15 warnings about mismatched `calloc` arguments.
- Bugfix in `src/sr_tiny.c`: xorshift32 parameters: now they are (13,17,5)
  instead of (17,13,5).
- `undef` were added to battery files to simplify unity builds of `smokerand`
  executable.
- CMakeLists.txt cleanup.

## [0.43] - 2025-12-07

### Added

- Algorithms `threefish1024`, `mwc63x2`, `xtea2`, `xtea2_64`.
- Experimental nonlinear generators `rge256lite`, `rge256ex`, `rge256exctr`,
  `rge512ex`, `rge512exctr`.
- Custom batteries implemented as shared libraries are supported now, see
  the `apps/bat_example.c` and `include/smokerand/plugindefs.h` files.
  It allows to use TestU01 as a plugin (see the
  https://github.com/alvoskov/TestU01-threads repository with such plugin
  containing a multi-threaded version of TestU01)
- New command line key `--testname=name`. Now it is possible to
  write e.g. `--testname=gap16_count0` instead of manual search of numeric
  testid for the `--testid=id` key.

### Changed

- Bug was fixed in the `gap16_count0` test: occasional false failures for
  cryptographic algorithms (wrong computation of `[value .. 0 .. value]`
  gaps percentage was fixed). The bug was likely introduced in v0.41 after
  refactoring after enabling of `-Wconversion` flag.

## [0.42] - 2025-11-16

### Added

- The first public release.
- ChaCha8 added to the `chacha` PRNG. Also AVX2 version of ChaCha now returns
  the same sequence as the portable version.
- `ranrot8tiny`, `ranrot16tiny`, `ranrot32tiny`, `ranrot64tiny` custom PRNGs.

### Changed

- Some code cleanup.

## [0.41] - 2025-11-10

### Added

- The `--seed` command line key was added, it allows to use two kinds of seeds
  for the internal seeder based on Blake2s and ChaCha20. Their usage allows to
  fully reproduce any test battery run for deterministic PRNG.
- Tests dispatcher for multithreaded mode made fully deterministic that made
  fully reproducible runs possible.
- License texts for Blake2s and MIXMAX were added.
- Some scripts for PRNG self-tests and `express` battery runs were added.

### Changed

- Improvements and bugfixes in initialization procedures of several PRNGs.
- Code cleanup and some bugfixes after `-Wconversion` and `-Wpedantic` flags.


## [0.40] - 2025-10-25

### Added

- DJGPP preliminary support; plugins with pseudorandom number generators are
  compiled as DXE3 modules using the `dxe3gen` linker from DJGPP.
- Custom entropy collector based on RDTSC and the system PIC for such platforms
  as Open Watcom DOS32 and DJGPP.

### Changed

- Some bugfixes and code cleanup.


## [0.39] - 2025-10-15

### Added

- `mt19937_64`: a 64-bit version of Mersenne Twister, two modifications.
- Custom `jctr32` and `jctr64` generators based on experimental block ciphers
  by Bob Jenkins. These block ciphers were turned to the construction
  resembling the ChaCha20 stream cipher.

### Changed

- `mt19937`: code cleanup and additon of a test vector.


## [0.38] - 2025-09-28

### Added

- New seeds generator, now it is based on ChaCha20 and uses `/dev/urandom`
  or MS Windows built-in CSPRNG for seeding (if available).
- New generators were added: `blabla` (experimental 64-bit version of `chacha`),
  `lcg42` and some other generators.

### Changed

- Some bugfixes.


## [0.37] - 2025-06-28

### Added

- The `gap_inv8` test was added to the `brief`, `default` and `full` batteries,
  it is required to catch the `swbmwc32` generator and probably other scrambled
  subtract-with-borrow generators. The test is not very sensitive but may also
  detect additive/subtractive lagged Fibonacci generators with small states.
- Some new generators were added: e.g. `combo`, `ncombo`, `mzran13`,
  `mtc8/16/32/64`, `kiss96` (and other KISSes), `swbmwc32`, `swbmwc64`, reduced
  versions of `gjrand` etc.


## [0.36] - 2025-06-15

### Added

- Several new xoroshiro generators: `xoroshiro32pp`, `xoroshiro64pp`,
  `xoroshiro64*`, `xoroshiro64**` etc.
- Updated `biski64` generator, `biski64_alt` modification that passes the
  `hamming_distr` test (pairwise xoring).
- Several new KISS family generators including the custom `kiss64_awc`
  generator that doesn't contain multiplications.
- Several new MWC and SWB generator including the `cswb4288` generator
  by G. Marsaglia; the `cswb4288` PRNG is interesting for `gap16_count0`
  test checking (it fails this test). The `cmwc4827` also fails this test.
- New custom SMWC (scrambled MWC) family: experimental.
- `hamming_distr` test: bugfix, now it checks if PRNG output is wider
  than declared. In earlier versions it causes segfaults.
- `ranval64` chaotic generator by Bob Jenkins also known as RKISS.


## [0.35] - 2025-05-02

### Added

- Several new generators: `biski64`, `melg19937`, `mwc8222`, `xabc`,
  Wichmann-Hill (1982,2006), several inverse congruential generators.


## [0.34] - 2025-05-01

### Added

- Several new generators.
- The new `hamming_distr` test that is based on calculation of n-bit blocks
  Hamming weights and analysis of their distribution. Also processes pairwise
  XORs of that blocks. It was added to the `brief`, `default` and `full`
  batteries.


## [0.33] - 2025-04-10

### Added

- A portable implementation of 128-bit arithmetics subset was added to the
  header files (see `include/smokerand/int128defs.h`). It is designed mainly
  for 128-bit LCGs.
- A new nonlinear generator `wob2m` by Bob Jenkins.
- A portable software implementation of AES was added.

### Changed

- All generators are either portable or at least have portable versions.


## [0.32] - 2025-03-28

### Added

- The variants of the `xxtea` algorithm with 128-bit and 256-bit blocks
  were added (selected by means of the `--param=mode` command line option).
  Options: `scalar-128`, `avx2-128`, `scalar-256`, `avx2-256`.


## [0.31] - 2025-03-26

### Added

- The `mwc32xxa8`, `mwc40xxa8`, `mwc48xxa16`, `mwc128xxa32`, `mwc256xxa16`,
  `threefry_avx`, `xtea` and `xtea_avx` generators were added.

### Changed

- `threefry` and `threefry_avx` generators now support `Threefry` and
  `Threefish` modes as `--param=mode`.
- Improved debug output in the `gap` and `gap16_count0` tests.


## [0.30] - 2025-03-18

### Added

- `apps/test_crand.c`: an example of PRNG testing using static linking with
  SmokeRand core.

### Changed

- `brief` battery extended with the `mod3` test. It is fast but catches some
  nonlinear generators such as `ara32` and `flea32x1`.
- `radixsort64`: switches now to `quicksort64` if there is not enough memory
  for the internal buffers.
- 64-bit birthday paradox uses the custom `quicksort64` instead of `qsort`:
  a slight improvement in performance was achieved.
- Entropy module ror64 bugfix.

### Removed

- `testgens` removed because 32-bit DOS versions of SmokeRand supports DLLs now.
  And for other platforms without shared library support the examples from
  `apps/test_crand.c` and `apps/test_cpp11.cpp` are much more useful.


## [0.29] - 2025-03-16

### Added

- DLL support for 32-bit DOS version was added by means of implementation of
  a simplified PE32 loader.

### Changed

- `express` battery extended: `bspace4_8d` and `bspace8_4d` tests were added.
  It allows to detect flaws in `xorwow` and `mwc1616` generators respectively.
  The `sr_tiny` executable (C89 implementation of `express` battery) was also
  upgraded.
- Improved makefiles for Open Watcom C: freestanding DLLs, 32-bit and 16-bit
  DOS versions.
- Improvements and simplification in a multithreaded battery launcher: dynamic
  assignment of tests to threads, randomization. Estimated times and RAM
  usage intensity were removed from tests info: they were not relevant and
  accurate anyway.
- Some bugfixes in makefiles, especially for zig cc (clang). Now freestanding
  libraries linking is also supported for zig cc / clang.


## [0.28] - 2025-03-10

### Added

- `gap16_count0`: "not enough memory" messages added.
- `Makefile.d32` file for building a simplified version of SmokeRand 
  for 32-bit DOS extenders using Open Watcom C.
- `testgens`: a simplified version of SmokeRand for platforms without DLL
  support. Mainly a hack for DOS version.
- `xoshiro128+` and `xoshiro128++` generators were added.
- Internal self-tests for some LFSR generators were added.


## [0.27] - 2025-03-07

### Changed

- Improved computation of p-values for the linear complexity test.
- Bugfix in the rrmxmx generator.
- Test vectors for some generators.
- Generators source files are renames (`_shared` suffix excluded).


## [0.26] - 2025-03-05

- Multithreading support was transferred to a separate file.
- Improved threads IDs printing.
- `make install`, `make uninstall` and deb package support
  for UNIX-like systems was added.


## [0.25] - 2025-03-04

### Added

- lrnd64 (a modification of lrnd32-1023) generator.
- Open Watcom C support for Windows NT target. It is always a 32-bit build
  and may have performance issues, especially with modern CSPRNGs. But it
  was successfully tested in FreeDOS (HX DOS Extender).

### Changed

- Extension of Lua scripts for Ninja build system.
- `freq` battery now shows bytes/words that caused failure.


## [0.24] - 2025-02-25

### Added

- man page draft added.
- lua script for build.ninja.
- A new `--report-brief` key for brief final reports.

### Changed

- `aesni` fixes for clang.
- PractRand results updated for some generators.


## [0.23] - 2025-02-12

### Added

- efiix64x48, DES-CTR, xorgens were added.

### Changed

- In `full` battery number of bits in linearcomp tests was increased to
  1 million, mainly due to experiments with lower bits of xorgens and
  other scrambled LFSRs.


## [0.22] - 2025-02-09

### Added

- LXM PRNG
- Scripted version of the `ising` battery.

### Changed

- Refactoring.


## [0.21] - 2025-02-08

- Scripted versions of all four general purpose batteries: `express`, `brief`,
  `default`, `full`.
- Refactoring of C versions of batteries.

## [0.20] - 2025-02-07

### Added

- Preliminary support of user-defined batteries stored in text files.
- Philox2x32 and 'squares' CBPRNG by B.Widynski.

### Changed

- Refactoring that allowed to get rid of a lot of small functions in the
  battery description (support of user-defined data for tests was added).


## [0.19] - 2025-01-02

### Added

- CSPRNG based on Magma GOST R 34.12-2015 block cipher (CTR and CBC modes).


## [0.18] - 2025-01-31

- segfault was fixed in the `gap16_count0` test and memory leaks --- in
  the `nbit_words_freq_test` test.
- Small refactoring of the `gap16_count0` test.
- AVX2 versions of xoroshiro128++ and xorshift128+ (new PRNG)
- Improved seed generator, uses more entropy sources and machine ID.


## [0.17] - 2025-01-29

- Birthday test now works with 32-bit generators.
- New PRNGs including Threefry2x64x20 (scalar and AVX2 versions).


## [0.16] - 2024-12-23

- Speck128/128 with reduced number of rounds.
- `dos16` renamed to `express`.
- Correct program termination in the case of PRNG example allocation failure.
  It may occur in the case of incorrect optional parameter.


## [0.15] - 2024-12-16

- RC4OK generator was added.
- Fine tuning of some `hamming_ot_low` tests in `full` battery: samples sizes
  are doubled.
- Added results of several tests.
- `-O3` key in `Makefile.gnu`.


## [0.14] - 2024-12-12

- AES-128 based PRNG added (only for x86-64 processors with AESNI support).
- Bugfix in linearcomp test (memory leak).
- An improved report in `sr_tiny.c` --- compact version of `dos16` battery for
  16-bit computers.


## [0.13] - 2024-12-09

### Changed

- Bugfix in `nbit_words_freq_test`: more accurate sample size. Also input
  arguments were packed into structure.
- `dos16` battery: samples sizes are changed to fit into ~64 MiB of data
  (16 MiB of data for hypothetical sample reusage between tests). Preparation
  to finishing its compact 16-bit version.


## [0.12] - 2024-12-09

### Added

- SumCollector test.
- Several new generators.

### Changed

- Bugfix in `nbit_words_freq_test`: in the case of 16-bit words the words
were overlapping (shift was fixed).


## [0.11] - 2024-12-02

### Added

- ranrot32 PRNG.
- Also a new modification of Hamming weights based test was added to `default`
  and `full` battery (uses 256-bit words, allows to find longer-range
  correlations and detect lagged Fibonacci generators and RANROT).


## [0.1] - 2024-12-01

An initial version.

Requires some testing, extension of documentation, completion of `dos16`
battery implementation for 16-bit computers. Tests lists for batteries are
frozen before 1.0 release.
