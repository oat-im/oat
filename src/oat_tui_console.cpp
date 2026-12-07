// The part of oat_tui that touches the operating system: the console and the
// Application over it. A unit of its own, so the platform's headers stay out
// of the rest.
#ifdef _WIN32
#  include "tui/console_windows.cpp"
#else
#  include "tui/console_posix.cpp"
#endif
#include "tui/app.cpp"
