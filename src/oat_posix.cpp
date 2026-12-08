// Unity build of oat_posix, the headless posix backend for Linux and macOS:
// the shared sources, then the OS layer over POSIX, std::filesystem and
// pthreads, then sockets and the poll loop.
#include "os/error.cpp"
#include "os/path.cpp"
#include "os/fs.cpp"
#include "os/file.cpp"
#include "os/dylib.cpp"
#include "os/jobs.cpp"
#include "os/random.cpp"
#include "os/posix/init.cpp"
#include "os/posix/time.cpp"
#include "os/posix/dylib.cpp"
#include "os/posix/fs.cpp"
#include "os/posix/file.cpp"
#include "os/posix/thread.cpp"
#include "os/posix/socket.cpp"
#include "os/posix/poll.cpp"
