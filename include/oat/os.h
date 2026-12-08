// oat/os.h - umbrella header for the OS layer (threads, jobs, files, paths,
// time, secure random numbers, library loading). The same declarations are
// implemented by two backends, and a program links exactly one: oat_os (sdl3)
// for games and tools, oat_posix (posix) for headless servers on Linux and
// macOS. No system or SDL header is included from here.
#pragma once

#include "os/dylib.h"
#include "os/file.h"
#include "os/fs.h"
#include "os/init.h"
#include "os/jobs.h"
#include "os/path.h"
#include "os/random.h"
#include "os/thread.h"
#include "os/time.h"
