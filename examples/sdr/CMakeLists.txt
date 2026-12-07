# oat_sdr: a receiver display, oat::math feeding oat::tui's charts. The console
# layer is the dashboard example's.

if(WIN32)
  set(SDR_CONSOLE ../tui_dashboard/console_windows.cpp)
else()
  set(SDR_CONSOLE ../tui_dashboard/console_posix.cpp)
endif()

add_executable(oat_sdr main.cpp ${SDR_CONSOLE})
target_include_directories(oat_sdr PRIVATE ../tui_dashboard)
target_link_libraries(oat_sdr PRIVATE oat_tui oat_math)
oat_internal_warnings(oat_sdr)
