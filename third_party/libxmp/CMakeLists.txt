# Pinned upstream lite source closure; no archive depackers or external formats.
add_library(ssa_xmp_lite STATIC
    src/lite/lite-virtual.c
    src/lite/lite-format.c
    src/lite/lite-period.c
    src/lite/lite-player.c
    src/lite/lite-read_event.c
    src/lite/lite-misc.c
    src/lite/lite-dataio.c
    src/lite/lite-lfo.c
    src/lite/lite-scan.c
    src/lite/lite-control.c
    src/lite/lite-filter.c
    src/lite/lite-effects.c
    src/lite/lite-mixer.c
    src/lite/lite-mix_all.c
    src/lite/lite-load_helpers.c
    src/lite/lite-load.c
    src/lite/lite-filetype.c
    src/lite/lite-hio.c
    src/lite/lite-smix.c
    src/lite/lite-memio.c
    src/lite/lite-rng.c
    src/lite/lite-win32.c
    src/lite/lite-flow.c
    src/lite/lite-common.c
    src/lite/lite-itsex.c
    src/lite/lite-sample.c
    src/lite/lite-xm_load.c
    src/lite/lite-mod_load.c
    src/lite/lite-s3m_load.c
    src/lite/lite-it_load.c)
target_include_directories(ssa_xmp_lite PUBLIC include)
target_compile_definitions(ssa_xmp_lite PUBLIC LIBXMP_STATIC PRIVATE LIBXMP_CORE_PLAYER LIBXMP_CORE_DISABLE_IT)
if(MSVC)
    target_compile_definitions(ssa_xmp_lite PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
else()
    target_link_libraries(ssa_xmp_lite PUBLIC m)
endif()
