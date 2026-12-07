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

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
if(MSVC)
  # oat builds with exceptions off, and so does everything that links it.
  string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

find_package(oat CONFIG REQUIRED)

add_executable(oat_vcpkg_consumer src/main.cpp)
target_link_libraries(oat_vcpkg_consumer PRIVATE oat::core oat::tui oat::math)
if(WIN32)
  target_link_libraries(oat_vcpkg_consumer PRIVATE oat::sdl3)
else()
  target_link_libraries(oat_vcpkg_consumer PRIVATE oat::posix)
  target_compile_definitions(oat_vcpkg_consumer PRIVATE CONSUMER_HAS_POSIX=1)
endif()
oat_enable_lint(oat_vcpkg_consumer ${CMAKE_CURRENT_SOURCE_DIR}/src)

enable_testing()
add_test(NAME oat_vcpkg_consumer COMMAND oat_vcpkg_consumer)
