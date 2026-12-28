cmake_minimum_required(VERSION 3.20)
project(ssa_coop_acceptance LANGUAGES C)
if(NOT WIN32)
    message(FATAL_ERROR "Campaign acceptance drives the Windows game frontend")
endif()
# Rebuild the same engine libraries in isolation from the distribution.
add_subdirectory(../.. engine EXCLUDE_FROM_ALL)
get_target_property(frontend_libraries ssa_coop_frontend_check LINK_LIBRARIES)
add_executable(ssa_coop_acceptance peer.c ../../platform/win32/audio_win32.c
    ../../platform/win32/profile_win32.c ../../platform/win32/game.manifest)
target_compile_definitions(ssa_coop_acceptance PRIVATE UNICODE _UNICODE)
target_compile_features(ssa_coop_acceptance PRIVATE c_std_11)
target_link_libraries(ssa_coop_acceptance PRIVATE ${frontend_libraries})
