cmake_minimum_required (VERSION 3.5)
project (SmokeRand)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Compiler settings
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMODULE_C_FLAGS )
set(CMODULE_LINK_FLAGS " ")
if (CMAKE_C_COMPILER_ID STREQUAL "GNU")
    set(CMODULE_LINK_FLAGS "-nostdlib -lgcc")
    list(APPEND CMODULE_C_FLAGS -fno-tree-slp-vectorize)
    list(APPEND CMODULE_C_FLAGS -ffreestanding)    
    add_compile_options(-march=native -O3 -Werror -Wall -Wextra)
    add_compile_options(-Wstrict-aliasing=1 -Wpedantic -Wshadow -Wconversion)
    add_compile_options(-Wvla -Wcast-align=strict)
elseif(CMAKE_C_COMPILER_ID STREQUAL "OpenWatcom")
    set(CMODULE_LINK_FLAGS " ")
    set(CMODULE_C_FLAGS " ")
    # Add -DNO_CPU_EXTENSIONS to cflags if RDTSC is not desired
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -za99 -DNOTHREADS")
endif()

# Some CMake settings
#set(CMAKE_VERBOSE_MAKEFILE ON)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_SHARED_LIBRARY_PREFIX )
add_definitions(-D_CRT_SECURE_NO_WARNINGS)

# Check if math library is required to link
# It is a workaround for different behaviour of GCC and MSVC
# GCC in GNU/Linux cannot work without -lm key, MSVC
# cannot work WITH it, MinGW tolerates both variants
if (NOT MSVC)
    find_library(M_LIB m)
    if (M_LIB)
        set(COMMON_LIBS m)
    endif()
endif()

add_library(smokerand_core
    src/base64.c        include/smokerand/base64.h
    src/core.c          include/smokerand/core.h
    src/coretests.c     include/smokerand/coretests.h
    src/cpuinfo.c       include/smokerand/cpuinfo.h
    src/blake2s.c       include/smokerand/blake2s.h
    src/entropy.c       include/smokerand/entropy.h
    src/extratests.c    include/smokerand/extratests.h
    src/lfsr_period.c   include/smokerand/lfsr_period.h
    src/lfsr_period_factors.c include/smokerand/lfsr_period_factors.h
    src/lineardep.c     include/smokerand/lineardep.h
    src/fileio.c        include/smokerand/fileio.h
    src/hwtests.c       include/smokerand/hwtests.h
    src/specfuncs.c     include/smokerand/specfuncs.h
    src/threads_intf.c  include/smokerand/threads_intf.h
    include/smokerand/apidefs.h
    include/smokerand/cinterface.h
    include/smokerand/int128defs.h
    include/smokerand/plugindefs.h
    include/smokerand/utils.h
    include/smokerand/version.h
    include/smokerand/x86exts.h    
    include/smokerand_core.h
)
target_include_directories(smokerand_core PRIVATE include)

add_library(smokerand_bat
    src/bat_express.c include/smokerand/bat_express.h
    src/bat_default.c include/smokerand/bat_default.h
    src/bat_brief.c   include/smokerand/bat_brief.h
    src/bat_file.c    include/smokerand/bat_file.h
    src/bat_full.c    include/smokerand/bat_full.h
    src/bat_special.c include/smokerand/bat_special.h
    include/smokerand_bat.h)
target_include_directories(smokerand_bat PRIVATE include)

# Executables
# a) Main executables
set(EXECUTABLES smokerand sr_speed test_syscrypto)
foreach(exec ${EXECUTABLES})
    add_executable(${exec} apps/${exec}.c)
    target_include_directories(${exec} PRIVATE include)
    target_link_libraries(${exec} smokerand_bat smokerand_core ${COMMON_LIBS})
endforeach()

# b) Simplified version
add_executable(sr_tiny apps/sr_tiny.c src/specfuncs.c)
target_include_directories(sr_tiny PRIVATE include)
target_link_libraries(sr_tiny ${COMMON_LIBS})

# c) PE loader for 32-bit systems
add_executable(peparse apps/peparse.c src/pe32loader.c)
target_include_directories(peparse PRIVATE include)
target_link_libraries(peparse smokerand_core ${COMMON_LIBS})

# d) Some tests
set(TESTS calibrate_dc6 calibrate_linearcomp calibrate_mod3
    find_xorshift_params
    test_base64 test_funcs test_lfsr_period test_rdseed)
foreach(testname ${TESTS})
    add_executable(${testname} apps/${testname}.c)
    target_include_directories(${testname} PRIVATE include)
    target_link_libraries(${testname} smokerand_core ${COMMON_LIBS})
endforeach()

# e) Call batteries from C++
add_executable(test_cpp11 apps/test_cpp11.cpp)
target_include_directories(test_cpp11 PRIVATE include)
target_link_libraries(test_cpp11 smokerand_bat smokerand_core ${COMMON_LIBS})

# f) crand uses standard library, so we can't link it as a freestanding
# dynamic linked (shared) library.
add_executable(test_crand apps/test_crand.c)
target_include_directories(test_crand PRIVATE include)
target_link_libraries(test_crand smokerand_bat smokerand_core ${COMMON_LIBS})

# Generators list
set (GENERATORS
    a5rand a5rand32 a5rand32w a5randw aes128 aesdec2 alfib alfib64x5 
    alfib8x5 alfib_lux alfib_mod ara32 ara64 arata arx32 arx64 arxfw16 
    arxfw16ex2 arxfw32 arxfw64 arxfw8 arxfw8ex arxfw8ex2 arxfw8ex3 
    bbs64 biski16 biski16_alt biski16_mul biski32 biski32_alt biski64 
    biski64sh biski64_alt biski64_mul biski8 biski8_alt biski8_mul 
    blabla chacha chip32 chip64 chip8 cmwc4096 cmwc4827 combmrg96 
    combo coveyou128 coveyou64 cswb4288 cswb4288_64 cwg64 dandelion128 
    dandelion32 dandelion64 des drand48 efiix64x48 flea32x1 fwfarx128ctr 
    fwfarx256ctr ghsc128 ghsc256 ghsc64 ghsc64_mod ghsc64_old gjrand16 
    gjrand32 gjrand64 gjrand8 gmwc128 grube73_mrg2 grube73_mrg3 hc256 
    hicg64 ia ia64 ibaa icg128_p2 icg31x2 icg64 icg64_p2 isaac isaac64 
    jctr32 jctr64 jkiss jkiss32 jlkiss64 kiss03 kiss03_64 kiss11_32 
    kiss11_64 kiss32rot kiss4691 kiss64 kiss64rot kiss93 kiss96 kiss99 
    komirand komirand16 komirand16w komirand32 komirand32w komirandw 
    konadare192 kuzn lcg127prime lcg128 lcg128prime lcg32prime lcg32sc 
    lcg42 lcg61prime lcg64 lcg64bd lcg64prime lcg64sc lcg64sc2 lcg69069 
    lcg96 lcg_hp48 lea leptonflurry32x1 leptonflurry32x2 leptonflurry32x4 
    lfib4 lfib4_u64 lfib_par lfib_ranmar lfsr113 lfsr258 loop_7fff_w64 
    loop_antigap_w64 lrnd64_1023 lrnd64_255 lxm_64x128 macmarsa mad0 
    magma mall16ex mall32 mall64 melg19937 melg44497 melg607 minstd 
    mixmax mlfib17_5 mrc16 mrc32 mrc64 mrg32k3a mrg_1597_2 mrg_denglin_2 
    mrg_denglin_4 mrsf32 mrsf64 msws msws64 msws64x msws_ctr mt19937 
    mt19937_64 mtc16 mtc32 mtc64 mtc64hi mtc8 mularx128 mularx128_str 
    mularx128_u32 mularx256 mularx64_r2 mularx64_u32 mulberry32 mwc128 
    mwc128x mwc128xxa32 mwc128x_32 mwc1616 mwc1616p mwc1616x mwc16x6 
    mwc16_32 mwc192 mwc2110_u64 mwc256 mwc256xxa64 mwc3232x mwc32x 
    mwc32xxa8 mwc40xxa8 mwc4159_u64 mwc4691 mwc48xxa16 mwc59 mwc63x2 
    mwc64 mwc64k2a2 mwc64k3a3 mwc64k3a3eq mwc64x mwc64x_u31 mwc64_2p58 
    mwc8222 mwc8222_v2 mwcfp mwcsc_kiss96 mwc_decimal mwc_kiss96 
    mzran13 nasam ncombo pcg128 pcg32 pcg32_dxsm pcg32_xsl_rr pcg64_64 
    pcg64_dxsm pcg64_xsl_rr pelican philox philox2x32 philox32 poly96 
    pqrng128 pqrng32 pqrng64 prvhash12c prvhash12cw prvhash16c prvhash16cw 
    prvhash64c prvhash64cw r1279 r250 ran ran2 randu ranecu ranhash 
    ranlim32 ranlux48 ranluxpp ranq1 ranq2 ranrot16tiny ranrot32 
    ranrot32tiny ranrot64tiny ranrot8tiny ranrot_bi ranshi ranval 
    ranval64 rapidrand128 rc4 rc4ok rdrand rge256ex rge256exctr rge256lite 
    rge512ex rge512exctr romuduojr romuduojrw romumono romutrio rrmxmx 
    rwc16446 rwc32 rwc32sm rwc32u48 rwc4157 rwc64 rwc64large sapparot 
    sapparot2 sapparot2_64 seed seiran128 sezgin63 sfc16 sfc32 sfc64 
    sfc8 shioi128 shr3 sirius128 sirius64 sirius64_bad skiss32 skiss64 
    smwc16x8 smwc192 smwc192lux smwc24 smwc48 smwc48lux smwc8x16 
    smwc96 speck128 speck128sc speck64_128 splitmix splitmix32 splitmix32cbc 
    splitmix_g1 sqxor sqxor32 stormdrop superduper64 superduper73 
    superduper96 swb swb53dec swb64sc swblarge swblux swblux64 swbmwc32 
    swbmwc64 swbw taus88 tf0duper32 tf0duper64 tf0mwc64 tf0_128 tf0_32 
    tf0_32sc2 tf0_32sc3 tf0_64 tf0_64sc tf0_64sc2 tf0_ctr128 tf0_ctr64 
    tf0_ctr64_v2 threefish1024 threefry threefry2x64 thurst tinymt32 
    tinymt64 tt1600mrt tt800 tychei tychei64 tychei64w tylo64 ultra 
    ultra64 v3b w1rand wanghash64 well1024a weyl wich1982 wich2006 
    wob2m wyrand wyrand128 xabc16 xabc32 xabc64 xabc8 xkiss16sh_awc 
    xkiss16_awc xkiss32sh_awc xkiss32_awc xkiss32_awc_rot xkiss64_awc 
    xkiss8_awc xorgens xorgens1024 xorgens256 xorgens512 xormix32 
    xormix64 xormix64ctr xoroshiro1024st xoroshiro1024stst xoroshiro128 
    xoroshiro128aox xoroshiro128p xoroshiro128pp xoroshiro128pp_vec 
    xoroshiro32 xoroshiro32pp xoroshiro48w16ppp xoroshiro48w8ppp 
    xoroshiro64aox xoroshiro64pp xoroshiro64st xoroshiro64stst xoroshiro64w16pp 
    xorrot128 xorrot128mn xorrot128w32 xorrot128w32mrt xorrot160 
    xorrot24 xorrot256 xorrot256mrt xorrot32 xorrot320 xorrot512 
    xorrot512mrt xorrot64 xorrot64mn xorrot64mrt xorrot64w16 xorrot64w16nn 
    xorrot64w32 xorrot64w32mn xorrot64w8arx xorrot64w8sc xorshift128 
    xorshift128p xorshift128pp xorshift128rp xorshift160 xorshift192 
    xorshift256 xorshift320 xorshift64 xorshift64st xorshift7 xorshift96 
    xorwow xorwow_mod xorwow_w64 xoshiro128aox xoshiro128p xoshiro128pp 
    xoshiro256p xoshiro256pp xoshiro256pp_mod xoshiro256stst xoshiro512pp 
    xsadd xsh xtea xtea2 xtea2_64 xxtea yasmarang zibri128 zibri128ex 
    zibri192 zibri192ex zibri64ex ziff98 
)

# Examples of plugins, i.e. modules with PRNGs
foreach(prng_name ${GENERATORS})
    add_library(${prng_name} SHARED generators/${prng_name}.c include/smokerand/cinterface.h)
    set_target_properties(${prng_name} PROPERTIES LINK_FLAGS ${CMODULE_LINK_FLAGS})
    target_compile_options(${prng_name} PRIVATE ${CMODULE_C_FLAGS}) 
    set_target_properties(${prng_name} PROPERTIES ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/generators)
    set_target_properties(${prng_name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/generators)
    set_target_properties(${prng_name} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/generators)
    target_include_directories(${prng_name} PRIVATE include)
endforeach()
