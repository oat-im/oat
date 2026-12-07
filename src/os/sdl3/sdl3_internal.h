// Shared by the sdl3 backend's sources and oat_net. Not installed.
#pragma once

#include "../os_internal.h"

#include <SDL3/SDL.h>

namespace oat::os::detail {

// Remembers SDL's current error message and returns `e` as an error result.
inline std::unexpected<Error> fail(Error e) { return fail(e, SDL_GetError()); }

// oat's handles are SDL's pointers under another name; they are never
// dereferenced as the oat type.
inline SDL_IOStream* sdl(FileHandle* h) { return reinterpret_cast<SDL_IOStream*>(h); }
inline SDL_Thread* sdl(ThreadHandle* h) { return reinterpret_cast<SDL_Thread*>(h); }
inline SDL_Mutex* sdl(MutexHandle* h) { return reinterpret_cast<SDL_Mutex*>(h); }
inline SDL_Condition* sdl(CondVarHandle* h) { return reinterpret_cast<SDL_Condition*>(h); }
inline SDL_Semaphore* sdl(SemaphoreHandle* h) { return reinterpret_cast<SDL_Semaphore*>(h); }
inline SDL_SharedObject* sdl(LibraryHandle* h) { return reinterpret_cast<SDL_SharedObject*>(h); }

} // namespace oat::os::detail
