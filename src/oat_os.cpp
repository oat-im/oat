// Unity build of oat_os, the sdl3 backend: the shared sources, then thin
// wrappers over SDL3. The only native OS code is the secure random source,
// which SDL3 does not have.
#include "os/error.cpp"
#include "os/path.cpp"
#include "os/fs.cpp"
#include "os/file.cpp"
#include "os/dylib.cpp"
#include "os/jobs.cpp"
#include "os/random.cpp"
#include "os/sdl3/init.cpp"
#include "os/sdl3/time.cpp"
#include "os/sdl3/dylib.cpp"
#include "os/sdl3/fs.cpp"
#include "os/sdl3/file.cpp"
#include "os/sdl3/thread.cpp"
