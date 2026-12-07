# oat_sdr: a receiver display, oat::math feeding oat::tui's charts.
add_executable(oat_sdr main.cpp)
target_link_libraries(oat_sdr PRIVATE oat_tui oat_math)
oat_internal_warnings(oat_sdr)
