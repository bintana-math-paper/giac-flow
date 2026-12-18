# giac-flow -- a computer algebra library with textbook steps, on Giac.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# vendor/giac is GeoGebra's mirror of Giac (B. Parisse, R. De Graeve,
# Institut Fourier), with giac-flow's patches (bintana-math-paper/giac, branch
# giac-flow), at a pinned commit.  Its only prerequisites
# are GMP and MPFR.  The source list and the definitions follow its own
# CMakeLists.txt, which GeoGebra builds for Linux, macOS and Windows.
cmake_minimum_required(VERSION 3.24)
project(giac-flow VERSION 0.1.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# The two checks GIAC's own CMake offers, for the hardened/sanitizer CI job.
option(GIAC_FLOW_HARDENED_STL "Enable STL bounds checking (_GLIBCXX_ASSERTIONS / _LIBCPP_HARDENING_MODE_EXTENSIVE)" OFF)
option(GIAC_FLOW_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(GIAC_FLOW_HARDENED_STL)
    add_compile_definitions(
        _GLIBCXX_ASSERTIONS
        _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE)
endif()
if(GIAC_FLOW_SANITIZERS)
    # Giac's gen stores its tagged value in a deliberately misaligned 64-bit
    # word (gen.h, gen.cc): alignment is not a bug there and UBSan would print
    # it on every operation.
    add_compile_options(-fsanitize=address,undefined -fno-sanitize=alignment
                        -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=address,undefined -fno-sanitize=alignment)
endif()

# ThreadSanitizer for the API's timeout and interruption threads.  It is
# separate from GIAC_FLOW_SANITIZERS (ASan/UBSan): the two runtimes cannot
# be combined, and TSAN needs its own build.
option(GIAC_FLOW_TSAN "Enable ThreadSanitizer" OFF)
if(GIAC_FLOW_TSAN)
    if(GIAC_FLOW_SANITIZERS)
        message(FATAL_ERROR "GIAC_FLOW_TSAN and GIAC_FLOW_SANITIZERS are mutually exclusive")
    endif()
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=thread)
endif()

# GIAC_FLOW_STATIC_GMP and GIAC_FLOW_STATIC_MPFR link either statically, for
# a plugin or a library shipped where it is missing: the Bintana runtime for
# Windows carries GMP's DLL but not MPFR's, so its plugin links MPFR in and
# uses the runtime's GMP.  MSYS2's libmpfr.a is built against GMP's DLL
# (__imp___gmpn_*), so there a static MPFR goes with a shared GMP.
option(GIAC_FLOW_STATIC_GMP "Link GMP statically" OFF)
option(GIAC_FLOW_STATIC_MPFR "Link MPFR statically" OFF)
if(GIAC_FLOW_STATIC_GMP)
    find_library(GMP_LIBRARY NAMES libgmp.a REQUIRED)
else()
    find_library(GMP_LIBRARY NAMES gmp REQUIRED)
endif()
if(GIAC_FLOW_STATIC_MPFR)
    find_library(MPFR_LIBRARY NAMES libmpfr.a REQUIRED)
else()
    find_library(MPFR_LIBRARY NAMES mpfr REQUIRED)
endif()

set(GIAC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/vendor/giac/src/giac)
set(GIAC_SOURCES
    alg_ext.cc cocoa.cc csturm.cc derive.cc desolve.cc ezgcd.cc
    freeglut_stroke_roman.c gauss.cc gausspol.cc gen.cc global.cc help.cc
    identificateur.cc ifactor.cc index.cc input_lexer.cc input_parser.cc
    intg.cc intgab.cc isom.cc lin.cc maple.cc mathml.cc misc.cc modfactor.cc
    modpoly.cc moyal.cc opengl.cc pari.cc permu.cc plot.cc plot3d.cc prog.cc
    quater.cc risch.cc rpn.cc series.cc solve.cc sparse.cc subst.cc
    sym2poly.cc symbolic.cc tex.cc threaded.cc ti89.cc tinymt32.cc
    TmpFGLM.cpp TmpLESystemSolver.cpp unary.cc usual.cc vecteur.cc)
list(TRANSFORM GIAC_SOURCES PREPEND ${GIAC_DIR}/cpp/)

add_library(giac-core STATIC ${GIAC_SOURCES})
target_include_directories(giac-core PUBLIC ${GIAC_DIR}/headers)
target_compile_definitions(giac-core PUBLIC
    HAVE_NO_HOME_DIRECTORY GIAC_GGB IN_GIAC HAVE_LIB_PTHREAD
    GIAC_GENERIC_CONSTANTS TIMEOUT SIZEOF_VOID_P=8 HAVE_LIBMPFR
    VERSION="giac-flow")
if(UNIX)
    target_compile_definitions(giac-core PUBLIC
        HAVE_SYS_TIMES_H HAVE_UNISTD_H HAVE_SYS_TIME_H HAVE_SYSCONF)
endif()
if(APPLE)
    # vecteur.cc turns LAPACK on for every Apple build unless
    # DONT_USE_LIBLAPACK (GeoGebra's CMakeLists spells it LAPLACK, which does
    # nothing) and then includes f2c.h; Giac's own linear algebra is used
    target_compile_definitions(giac-core PUBLIC DONT_USE_LIBLAPACK CLANG)
endif()
if(WIN32)
    target_compile_definitions(giac-core PUBLIC
        GIAC_MPQS __MINGW_H MINGW32 HAVE_NO_SYS_TIMES_H
        HAVE_NO_SYS_RESOURCE_WAIT_H HAVE_NO_PWD_H HAVE_NO_CWD NO_CLOCK
        usleep= YY_NO_UNISTD_H)
endif()
# Giac reads its values through pointers of other types: strict aliasing
# breaks it (a segfault in factor), as its own builds know
target_compile_options(giac-core PUBLIC -fno-strict-aliasing)
target_compile_options(giac-core PRIVATE -w)
# giacintl.h: without HAVE_GETTEXT it claims <libintl.h> (_LIBINTL_H) and
# defines its own gettext, and libstdc++'s <locale> (messages_members.h) then
# finds no bindtextdomain; glibc has the real one.  On Apple it includes
# <libintl.h>, which macOS does not have, unless CLANG says otherwise (the
# only use of CLANG in Giac).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(giac-core PUBLIC HAVE_GETTEXT)
endif()
# MPFR must precede GMP
target_link_libraries(giac-core PUBLIC ${MPFR_LIBRARY} ${GMP_LIBRARY})

add_executable(giac-flow-eval tools/giac-flow-eval.cc)
target_link_libraries(giac-flow-eval PRIVATE giac-core)

# The step engine: FlowCE's src/steps.cc and src/analyze.cc (tommyb3ll,
# GPL-3.0), ported to the desktop Giac; src/steps/README.md says from where
# and what changed.
add_library(giac-flow-engine STATIC
    src/steps/steps.cc
    src/steps/analyze.cc
    src/steps/implicitdiff.cc
    src/steps/answer.cc
    src/steps/khicas_compat.cc
    src/steps/xcas_compat.cc)
target_include_directories(giac-flow-engine PUBLIC src/steps src/compat)
target_compile_definitions(giac-flow-engine PUBLIC FLOWCE_STEPS FLOWCE_SERIES FLOWCE_VECTORS)
find_package(Threads REQUIRED)
target_link_libraries(giac-flow-engine PUBLIC giac-core Threads::Threads)

execute_process(COMMAND git -C ${CMAKE_CURRENT_SOURCE_DIR}/vendor/giac rev-parse --short HEAD
                OUTPUT_VARIABLE GIAC_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT GIAC_COMMIT)
    set(GIAC_COMMIT "unknown")
endif()

# steps_text.h is generated from steps.cc's ST("...") texts by this script.
# Building the library does not regenerate it (the header is checked in);
# these targets regenerate it or check that it matches the source.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_custom_target(steps-text
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/catpack.py
                ${CMAKE_CURRENT_SOURCE_DIR}/src/steps/steps.cc
                ${CMAKE_CURRENT_SOURCE_DIR}/src/steps/steps_text.h ST st SP
        COMMENT "Regenerating src/steps/steps_text.h")
    add_custom_target(check-steps-text
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/catpack.py
                --check
                ${CMAKE_CURRENT_SOURCE_DIR}/src/steps/steps.cc
                ${CMAKE_CURRENT_SOURCE_DIR}/src/steps/steps_text.h ST st SP
        COMMENT "Checking src/steps/steps_text.h")
endif()

# The C API (include/giac-flow.h) over the engine.  Linking it, link the
# engine whole: implicitdiff registers itself at start and nothing calls it
# by name.
function(giac_flow_api target link_visibility)
    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
    target_include_directories(${target} PRIVATE vendor) # nlohmann/json.hpp (MIT)
    target_compile_definitions(${target} PRIVATE
        GIAC_FLOW_VERSION="${PROJECT_VERSION}" GIAC_FLOW_GIAC_COMMIT="${GIAC_COMMIT}")
    target_link_libraries(${target} ${link_visibility} "$<LINK_LIBRARY:WHOLE_ARCHIVE,giac-flow-engine>")
endfunction()

add_library(giac-flow STATIC src/api/giac-flow.cc)
giac_flow_api(giac-flow PUBLIC)

# The same API as a shared library for other programs: it exports the gf_*
# functions (GF_API) and keeps Giac's and the engine's symbols to itself.
add_library(giacflow SHARED src/api/giac-flow.cc)
giac_flow_api(giacflow PRIVATE)
target_compile_definitions(giacflow PRIVATE GIAC_FLOW_SHARED_BUILD)
target_compile_definitions(giacflow INTERFACE GIAC_FLOW_SHARED)
set_target_properties(giacflow PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    EXPORT_NAME giac-flow)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(giacflow PRIVATE "LINKER:--exclude-libs,ALL"
        "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/src/api/giacflow.map")
elseif(APPLE)
    target_link_options(giacflow PRIVATE
        "LINKER:-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/src/api/giacflow.exports")
endif()

# the C API on the command line, for the step corpus (corpus/)
add_executable(giac-flow-steps tools/giac-flow-steps.cc)
target_link_libraries(giac-flow-steps PRIVATE giac-flow)
target_include_directories(giac-flow-steps PRIVATE vendor)

# the library in a process of its own
add_executable(giac-flow-server tools/giac-flow-server.cc)
target_link_libraries(giac-flow-server PRIVATE giac-flow)

# the C API's tests
add_executable(giac-flow-test tests/api_test.cc)
target_link_libraries(giac-flow-test PRIVATE giac-flow)
target_include_directories(giac-flow-test PRIVATE vendor)

# Installing: the header, the shared library and the server, a CMake package
# (find_package(giac-flow), target giac-flow::giac-flow) and pkg-config.
install(FILES include/giac-flow.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(TARGETS giacflow
        EXPORT giac-flowTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(TARGETS giac-flow-server
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(EXPORT giac-flowTargets
        FILE giac-flowTargets.cmake
        NAMESPACE giac-flow::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/giac-flow)
configure_package_config_file(
    cmake/giac-flowConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/giac-flowConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/giac-flow)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/giac-flowConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/giac-flowConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/giac-flowConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/giac-flow)
file(RELATIVE_PATH GIAC_FLOW_PC_PREFIX
     "${CMAKE_INSTALL_FULL_LIBDIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
string(REGEX REPLACE "/$" "" GIAC_FLOW_PC_PREFIX "${GIAC_FLOW_PC_PREFIX}")
configure_file(cmake/giac-flow.pc.in
               ${CMAKE_CURRENT_BINARY_DIR}/giac-flow.pc @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/giac-flow.pc
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
