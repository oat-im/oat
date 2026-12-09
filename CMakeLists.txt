cmake_minimum_required(VERSION 3.29)
project(oat VERSION 0.2.5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# oat has no modules; scanning for them needs tools (clang-scan-deps) that a
# compiler package does not always bring along.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(OAT_BUILD_OS    "Build oat_os, the sdl3 OS backend (needs SDL3)" ON)
option(OAT_BUILD_POSIX "Build oat_posix, the headless POSIX OS backend (Linux and macOS)" OFF)
option(OAT_BUILD_TUI   "Build oat_tui, the terminal UI" OFF)
option(OAT_BUILD_MATH  "Build oat_math, signal processing (the Fourier transform, windows, spectra)" OFF)
option(OAT_SIMD       "Use NEON, SSE2, AVX2 or AVX-512 in oat_math, whichever the processor has; OFF builds the plain C++ kernels only" ON)
option(OAT_BUILD_NET   "Build oat_net (needs SDL3_net and the sdl3 backend)" OFF)
option(OAT_INSTALL "Generate install rules and the oat CMake package" ${PROJECT_IS_TOP_LEVEL})
option(OAT_BUILD_TESTS "Build the oat tests" ${PROJECT_IS_TOP_LEVEL})
option(OAT_BUILD_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})
option(OAT_BUILD_BENCH "Build the benchmarks (downloads EASTL unless OAT_BENCH_EASTL is OFF)" OFF)
option(OAT_BUILD_FUZZ "Build the libFuzzer harnesses in tests/fuzz (Clang only)" OFF)
option(OAT_OPTIMIZE_IN_DEBUG "Build the oat libraries with -O2 even in Debug (GCC and Clang)" ON)
option(OAT_WERROR "Treat warnings in oat and its tests as errors" OFF)
set(OAT_SANITIZE "" CACHE STRING "Sanitizers for a top-level build, e.g. address,undefined or thread")

if(OAT_BUILD_POSIX AND WIN32)
  message(FATAL_ERROR "OAT_BUILD_POSIX is unavailable on Windows: the posix backend is for Linux and macOS. "
                      "Use the sdl3 backend (OAT_BUILD_OS) instead.")
endif()

if(PROJECT_IS_TOP_LEVEL)
  if(MSVC)
    # CMake adds /EHsc by default; oat builds with exceptions off.
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  endif()
  if(OAT_SANITIZE)
    add_compile_options(-fsanitize=${OAT_SANITIZE} -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${OAT_SANITIZE})
  endif()
endif()

# Warnings for oat's own targets. Not propagated to consumers.
function(oat_internal_warnings target)
  if(MSVC)
    # C4611: the tests use setjmp to recover from an expected assert.
    target_compile_options(${target} PRIVATE /W4 /wd4611)
    if(OAT_WERROR)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    if(OAT_WERROR)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

# Every library is also reachable as oat::<name>, in the build tree and from
# the installed package, so both kinds of consumer write the same names.
set(OAT_LIBRARIES "")
function(oat_internal_library target name)
  oat_internal_warnings(${target})
  if(OAT_OPTIMIZE_IN_DEBUG AND NOT MSVC)
    target_compile_options(${target} PRIVATE $<$<CONFIG:Debug>:-O2>)
  endif()
  add_library(oat::${name} ALIAS ${target})
  set_target_properties(${target} PROPERTIES EXPORT_NAME ${name})
  list(APPEND OAT_LIBRARIES ${target})
  set(OAT_LIBRARIES "${OAT_LIBRARIES}" PARENT_SCOPE)
endfunction()

# A program links exactly one OS backend. Both define the same oat::os
# symbols; this makes CMake report the conflict before the linker does.
function(oat_internal_os_backend target name)
  set_target_properties(${target} PROPERTIES INTERFACE_OAT_OS_BACKEND ${name})
  set_property(TARGET ${target} APPEND PROPERTY COMPATIBLE_INTERFACE_STRING OAT_OS_BACKEND)
endfunction()

# ---------------------------------------------------------------------------
# Lint
# ---------------------------------------------------------------------------

set(OAT_LINT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_oat.cmake" CACHE INTERNAL "")
include(cmake/oatLint.cmake) # oat_enable_lint(<target> <dir>)
include(cmake/oatUse.cmake)  # oat_use(<target> [libraries] [LINT <dir>])

# ---------------------------------------------------------------------------
# Libraries
# ---------------------------------------------------------------------------

add_library(oat STATIC src/oat.cpp)
target_include_directories(oat PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
if(MSVC)
  target_compile_options(oat PUBLIC /GR-)
  target_compile_definitions(oat PUBLIC _HAS_EXCEPTIONS=0)
else()
  target_compile_options(oat PUBLIC -fno-exceptions -fno-rtti)
endif()
target_compile_features(oat PUBLIC cxx_std_23)
oat_internal_library(oat core)

# oat's own headers are linted with a wider allowlist.
add_custom_target(oat_self_lint
  COMMAND ${CMAKE_COMMAND} -DOAT_LINT_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include/oat -DOAT_LINT_MODE=oat
          -P ${OAT_LINT_SCRIPT}
  COMMENT "oat lint: include/oat"
  VERBATIM)
add_dependencies(oat oat_self_lint)

if(OAT_BUILD_OS)
  find_package(SDL3 REQUIRED CONFIG)
  add_library(oat_os STATIC src/oat_os.cpp)
  target_link_libraries(oat_os PUBLIC oat PRIVATE SDL3::SDL3)
  if(WIN32)
    target_link_libraries(oat_os PRIVATE advapi32) # the secure random source
  endif()
  oat_internal_library(oat_os sdl3)
  oat_internal_os_backend(oat_os sdl3)
endif()

if(OAT_BUILD_POSIX)
  set(THREADS_PREFER_PTHREAD_FLAG ON)
  find_package(Threads REQUIRED)
  add_library(oat_posix STATIC src/oat_posix.cpp)
  target_link_libraries(oat_posix PUBLIC oat PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
  oat_internal_library(oat_posix posix)
  oat_internal_os_backend(oat_posix posix)
endif()

if(OAT_BUILD_TUI)
  add_library(oat_tui STATIC src/oat_tui.cpp src/oat_tui_console.cpp)
  target_link_libraries(oat_tui PUBLIC oat)
  oat_internal_library(oat_tui tui)
endif()

if(OAT_BUILD_MATH)
  add_library(oat_math STATIC src/oat_math.cpp)
  target_link_libraries(oat_math PUBLIC oat)
  if(NOT OAT_SIMD)
    target_compile_definitions(oat_math PRIVATE OAT_SIMD=0)
  elseif((CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$" AND NOT CMAKE_OSX_ARCHITECTURES MATCHES "arm64")
         OR CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
    # The wide kernels, each in a unit of its own built for its instruction
    # set, and chosen when the program runs by what the processor has.
    target_sources(oat_math PRIVATE src/oat_math_avx2.cpp src/oat_math_avx512.cpp)
    target_compile_definitions(oat_math PRIVATE OAT_MATH_AVX=1)
    if(MSVC)
      set_source_files_properties(src/oat_math_avx2.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
      set_source_files_properties(src/oat_math_avx512.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX512")
    else()
      set_source_files_properties(src/oat_math_avx2.cpp PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma;-ffp-contract=fast")
      set_source_files_properties(src/oat_math_avx512.cpp PROPERTIES COMPILE_OPTIONS "-mavx512f;-mavx2;-mfma;-ffp-contract=fast")
    endif()
  endif()
  oat_internal_library(oat_math math)
endif()

if(OAT_BUILD_NET)
  if(NOT OAT_BUILD_OS)
    message(FATAL_ERROR "OAT_BUILD_NET needs OAT_BUILD_OS: oat_net is built on the sdl3 backend")
  endif()
  find_package(SDL3_net REQUIRED CONFIG)
  add_library(oat_net STATIC src/oat_net.cpp)
  target_link_libraries(oat_net PUBLIC oat_os PRIVATE SDL3_net::SDL3_net SDL3::SDL3)
  oat_internal_library(oat_net net)
endif()

oat_internal_define_os()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------

if(OAT_BUILD_TESTS)
  enable_testing()
  find_package(Threads REQUIRED)

  add_executable(oat_tests
    tests/test_main.cpp
    tests/test_base.cpp
    tests/test_memory.cpp
    tests/test_array.cpp
    tests/test_algo.cpp
    tests/test_str.cpp
    tests/test_map.cpp
    tests/test_pool.cpp
    tests/test_int128.cpp
    tests/test_uuid.cpp)
  target_link_libraries(oat_tests PRIVATE oat Threads::Threads)
  oat_internal_warnings(oat_tests)
  add_test(NAME oat_tests COMMAND oat_tests)

  # u128 and i128 as MSVC builds them, without the compiler's __int128, checked
  # against __int128 where there is one.
  if(NOT MSVC)
    add_executable(oat_int128_portable_tests tests/test_main.cpp tests/test_int128.cpp)
    target_compile_definitions(oat_int128_portable_tests PRIVATE OAT_INT128_PORTABLE=1)
    target_link_libraries(oat_int128_portable_tests PRIVATE oat Threads::Threads)
    oat_internal_warnings(oat_int128_portable_tests)
    add_test(NAME oat_int128_portable_tests COMMAND oat_int128_portable_tests)
  endif()

  # The OS tests check the behaviour every backend must have: the same sources
  # are built once against each. <tests> and its <peer> link <backend>.
  function(oat_internal_os_tests tests peer backend)
    add_executable(${tests}
      tests/test_main.cpp
      tests/test_os_base.cpp
      tests/test_os_path.cpp
      tests/test_os_file.cpp
      tests/test_os_random.cpp
      tests/test_os_thread.cpp)
    target_link_libraries(${tests} PRIVATE ${backend})
    oat_internal_warnings(${tests})
    add_test(NAME ${tests} COMMAND ${tests})
    # Both backends' tests work in the same directories and sweep the same
    # plugin copies, so they never run at the same time.
    set_tests_properties(${tests} PROPERTIES RESOURCE_LOCK oat_os_test_files)

    # A second process that hot-reloads the same plugin as the test.
    add_executable(${peer} tests/reload_peer.cpp)
    target_link_libraries(${peer} PRIVATE ${backend})
    oat_internal_warnings(${peer})
    add_dependencies(${tests} oat_test_plugin ${peer})
    target_compile_definitions(${tests} PRIVATE
      OAT_TEST_PLUGIN_PATH="$<TARGET_FILE:oat_test_plugin>"
      OAT_TEST_PEER_PATH="$<TARGET_FILE:${peer}>")
  endfunction()

  if(OAT_BUILD_OS OR OAT_BUILD_POSIX)
    # A tiny shared library for the dylib test to load.
    add_library(oat_test_plugin SHARED tests/plugin/plugin.cpp)
    set_target_properties(oat_test_plugin PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET default)
  endif()

  if(OAT_BUILD_OS)
    oat_internal_os_tests(oat_os_tests oat_reload_peer oat_os)
    target_compile_definitions(oat_os_tests PRIVATE OAT_TEST_BACKEND_SDL3=1)
  endif()

  if(OAT_BUILD_POSIX)
    oat_internal_os_tests(oat_posix_tests oat_posix_reload_peer oat_posix)

    file(GLOB oat_posix_net_test_sources CONFIGURE_DEPENDS tests/test_posix_*.cpp)
    add_executable(oat_posix_net_tests tests/test_main.cpp ${oat_posix_net_test_sources})
    target_link_libraries(oat_posix_net_tests PRIVATE oat_posix)
    oat_internal_warnings(oat_posix_net_tests)
    add_test(NAME oat_posix_net_tests COMMAND oat_posix_net_tests)
  endif()

  if(OAT_BUILD_OS AND OAT_BUILD_POSIX)
    # A target that links both backends is stopped by CMake, by name.
    add_test(NAME oat_rejects_two_backends
      COMMAND ${CMAKE_COMMAND} -S ${CMAKE_CURRENT_SOURCE_DIR}/tests/two_backends
              -B ${CMAKE_CURRENT_BINARY_DIR}/two_backends -G ${CMAKE_GENERATOR}
              -DOAT_ROOT=${CMAKE_CURRENT_SOURCE_DIR} -DSDL3_DIR=${SDL3_DIR}
              -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER})
    set_tests_properties(oat_rejects_two_backends PROPERTIES
      PASS_REGULAR_EXPRESSION "INTERFACE_OAT_OS_BACKEND")
  endif()

  if(OAT_BUILD_TUI)
    file(GLOB oat_tui_test_sources CONFIGURE_DEPENDS tests/test_tui_*.cpp)
    add_executable(oat_tui_tests tests/test_main.cpp ${oat_tui_test_sources})
    target_link_libraries(oat_tui_tests PRIVATE oat_tui)
    oat_internal_warnings(oat_tui_tests)
    add_test(NAME oat_tui_tests COMMAND oat_tui_tests)
  endif()

  if(OAT_BUILD_MATH)
    file(GLOB oat_math_test_sources CONFIGURE_DEPENDS tests/test_math_*.cpp)
    add_executable(oat_math_tests tests/test_main.cpp ${oat_math_test_sources})
    target_link_libraries(oat_math_tests PRIVATE oat_math)
    oat_internal_warnings(oat_math_tests)
    add_test(NAME oat_math_tests COMMAND oat_math_tests)
  endif()

  if(OAT_BUILD_NET)
    add_executable(oat_net_tests tests/test_main.cpp tests/test_net.cpp)
    target_link_libraries(oat_net_tests PRIVATE oat_net)
    oat_internal_warnings(oat_net_tests)
    add_test(NAME oat_net_tests COMMAND oat_net_tests)
  endif()

  # One of each container, for trying the debugger visualizers in debug/.
  add_executable(oat_visualizer_demo debug/visualizer_demo.cpp)
  target_link_libraries(oat_visualizer_demo PRIVATE oat)
  target_compile_options(oat_visualizer_demo PRIVATE $<IF:$<BOOL:${MSVC}>,/Zi,-g>)

  include(tests/compile_fail/compile_fail.cmake)

  # Tests of the lint: a directory it must accept, and directories it must reject.
  add_test(NAME oat_lint_accepts_good
    COMMAND ${CMAKE_COMMAND} -DOAT_LINT_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/lint_cases/good
            -P ${OAT_LINT_SCRIPT})
  foreach(case bad_include bad_quoted_include bad_std bad_std_move bad_value bad_arrow_value)
    add_test(NAME oat_lint_rejects_${case}
      COMMAND ${CMAKE_COMMAND} -DOAT_LINT_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/lint_cases/${case}
              -P ${OAT_LINT_SCRIPT})
    set_tests_properties(oat_lint_rejects_${case} PROPERTIES WILL_FAIL TRUE)
  endforeach()
endif()

if(OAT_BUILD_EXAMPLES)
  add_subdirectory(examples/consumer)
  if(OAT_BUILD_TUI)
    add_subdirectory(examples/tui_dashboard)
  endif()
  if(OAT_BUILD_TUI AND OAT_BUILD_MATH)
    add_subdirectory(examples/sdr)
  endif()

  # tui::Application on a pseudo-terminal: it draws, quits and restores the
  # terminal, also when killed.
  find_package(Python3 COMPONENTS Interpreter)
  if(OAT_BUILD_TESTS AND UNIX AND Python3_FOUND)
    foreach(example oat_tui_dashboard oat_sdr)
      if(TARGET ${example})
        add_test(NAME ${example}_on_a_pty
          COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/tui_pty.py $<TARGET_FILE:${example}>)
      endif()
    endforeach()
  endif()
endif()

# ---------------------------------------------------------------------------
# Install: find_package(oat CONFIG) gives oat::core and whichever of oat::sdl3,
# oat::posix, oat::tui, oat::math and oat::net were built.
# ---------------------------------------------------------------------------

if(OAT_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  set(OAT_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/oat")

  install(TARGETS ${OAT_LIBRARIES} EXPORT oatTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

  # Headers go in with the component they belong to.
  set(oat_include "${CMAKE_CURRENT_SOURCE_DIR}/include/oat")
  set(oat_include_dest "${CMAKE_INSTALL_INCLUDEDIR}/oat")
  install(FILES
    ${oat_include}/algo.h ${oat_include}/array.h ${oat_include}/atomic.h ${oat_include}/base.h
    ${oat_include}/int128.h ${oat_include}/map.h ${oat_include}/memory.h ${oat_include}/oat.h ${oat_include}/pool.h
    ${oat_include}/str.h ${oat_include}/uuid.h
    DESTINATION ${oat_include_dest})
  if(OAT_BUILD_OS OR OAT_BUILD_POSIX)
    install(FILES ${oat_include}/os.h DESTINATION ${oat_include_dest})
    install(DIRECTORY ${oat_include}/os DESTINATION ${oat_include_dest})
  endif()
  if(OAT_BUILD_POSIX)
    install(FILES ${oat_include}/posix.h DESTINATION ${oat_include_dest})
    install(DIRECTORY ${oat_include}/posix DESTINATION ${oat_include_dest})
  endif()
  if(OAT_BUILD_TUI)
    install(FILES ${oat_include}/tui.h DESTINATION ${oat_include_dest})
    install(DIRECTORY ${oat_include}/tui DESTINATION ${oat_include_dest})
  endif()
  if(OAT_BUILD_MATH)
    install(FILES ${oat_include}/math.h DESTINATION ${oat_include_dest})
    install(DIRECTORY ${oat_include}/math DESTINATION ${oat_include_dest})
  endif()
  if(OAT_BUILD_NET)
    install(FILES ${oat_include}/net.h DESTINATION ${oat_include_dest})
  endif()

  install(EXPORT oatTargets NAMESPACE oat:: DESTINATION ${OAT_INSTALL_CMAKEDIR})
  configure_package_config_file(cmake/oatConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/oatConfig.cmake"
    INSTALL_DESTINATION ${OAT_INSTALL_CMAKEDIR})
  write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/oatConfigVersion.cmake"
    COMPATIBILITY SameMinorVersion)
  install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/oatConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/oatConfigVersion.cmake"
    cmake/oatLint.cmake
    cmake/oatUse.cmake
    tools/check_oat.cmake
    DESTINATION ${OAT_INSTALL_CMAKEDIR})
endif()

if(OAT_BUILD_BENCH)
  add_subdirectory(bench)
endif()

if(OAT_BUILD_FUZZ)
  add_subdirectory(tests/fuzz)
endif()
