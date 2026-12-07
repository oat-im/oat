// Unity build of oat_os. Every function here is a thin wrapper over SDL3;
// there is no native OS code.
#include "os/sdl3/init.cpp"
#include "os/sdl3/time.cpp"
#include "os/dylib.cpp"
#include "os/path.cpp"
#include "os/sdl3/fs.cpp"
#include "os/sdl3/file.cpp"
#include "os/sdl3/thread.cpp"
#include "os/jobs.cpp"
