# A project that gets oat from vcpkg through the overlay port in
# packaging/vcpkg/ports, the way a game would. Not part of the main build:
#
#   VCPKG_BINARY_SOURCES=clear cmake -S tests/vcpkg_consumer -B build-consumer \
#     -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
#   cmake --build build-consumer && ctest --test-dir build-consumer
#
# Binary caching is off so that a package built from older sources cannot pass.
cmake_minimum_required(VERSION 3.29)
project(oat_vcpkg_consumer CXX)

if(MSVC)
  # oat builds with exceptions off, and so does everything that links it.
  string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

find_package(oat CONFIG REQUIRED)

add_executable(oat_vcpkg_consumer src/main.cpp)
# oat::os is the one OS backend of the package: sdl3 on Windows and posix
# elsewhere through vcpkg. An install that has both has no oat::os.
set(backend posix)
if(TARGET oat::os)
  set(backend os)
endif()
oat_use(oat_vcpkg_consumer tui math ${backend} LINT src)
if(NOT WIN32)
  target_compile_definitions(oat_vcpkg_consumer PRIVATE CONSUMER_HAS_POSIX=1)
endif()

enable_testing()
add_test(NAME oat_vcpkg_consumer COMMAND oat_vcpkg_consumer)
