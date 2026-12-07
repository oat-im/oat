# oat_tui_dashboard: a dashboard with a table, a log and a tile map of images.
add_executable(oat_tui_dashboard main.cpp dashboard.cpp)
target_link_libraries(oat_tui_dashboard PRIVATE oat_tui)
oat_internal_warnings(oat_tui_dashboard)
