# Must not configure: one target links both OS backends. Run by the test
# oat_rejects_two_backends with -DOAT_ROOT=<the oat source directory>.
cmake_minimum_required(VERSION 3.29)
project(oat_two_backends CXX)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(OAT_BUILD_OS ON)
set(OAT_BUILD_POSIX ON)
add_subdirectory("${OAT_ROOT}" oat)

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/main.cpp" "int main() { return 0; }\n")
add_executable(two_backends "${CMAKE_CURRENT_BINARY_DIR}/main.cpp")
target_link_libraries(two_backends PRIVATE oat::sdl3 oat::posix)
