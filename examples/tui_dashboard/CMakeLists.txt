# oat_tui_dashboard: oat::tui on a real terminal. The library does no I/O; the
# console layer (raw mode, size, waiting, the clock) is the example's own.

if(WIN32)
  set(TUI_DASHBOARD_CONSOLE console_windows.cpp)
else()
  set(TUI_DASHBOARD_CONSOLE console_posix.cpp)
endif()

add_executable(oat_tui_dashboard main.cpp dashboard.cpp ${TUI_DASHBOARD_CONSOLE})
target_link_libraries(oat_tui_dashboard PRIVATE oat_tui)
oat_internal_warnings(oat_tui_dashboard)
