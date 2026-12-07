#include "sdl3_internal.h"

namespace oat::os {

struct ThreadStart {
  Thread::Fn fn;
  void* ctx;
};

// SDL's entry point has its own calling convention on some targets, so the
// user's function is called through this.
static int SDLCALL thread_entry(void* data) {
  ThreadStart start = *static_cast<ThreadStart*>(data);
  Allocator h = heap();
  h.free(data, sizeof(ThreadStart));
  return start.fn(start.ctx);
}

Result<Thread> Thread::start(const char* name, Fn fn, void* ctx) {
  Allocator h = heap();
  ThreadStart* start = static_cast<ThreadStart*>(h.alloc(sizeof(ThreadStart), alignof(ThreadStart)));
  start->fn = fn;
  start->ctx = ctx;
  SDL_Thread* thread = SDL_CreateThread(thread_entry, name, start);
  if (!thread) {
    h.free(start, sizeof(ThreadStart));
    return detail::fail(Error::Unknown);
  }
  Thread t;
  t.handle = reinterpret_cast<ThreadHandle*>(thread);
  return t;
}

i32 Thread::join() {
  OAT_ASSERT(handle != nullptr);
  int status = 0;
  SDL_WaitThread(detail::sdl(handle), &status);
  handle = nullptr;
  return status;
}

const char* Thread::name() const { return handle ? SDL_GetThreadName(detail::sdl(handle)) : ""; }

Mutex Mutex::create() {
  Mutex m;
  m.handle = reinterpret_cast<MutexHandle*>(SDL_CreateMutex());
  OAT_CHECK(m.handle != nullptr);
  return m;
}
void Mutex::destroy() {
  SDL_DestroyMutex(detail::sdl(handle));
  handle = nullptr;
}
void Mutex::lock() { SDL_LockMutex(detail::sdl(handle)); }
bool Mutex::try_lock() { return SDL_TryLockMutex(detail::sdl(handle)); }
void Mutex::unlock() { SDL_UnlockMutex(detail::sdl(handle)); }

CondVar CondVar::create() {
  CondVar c;
  c.handle = reinterpret_cast<CondVarHandle*>(SDL_CreateCondition());
  OAT_CHECK(c.handle != nullptr);
  return c;
}
void CondVar::destroy() {
  SDL_DestroyCondition(detail::sdl(handle));
  handle = nullptr;
}
void CondVar::wait(Mutex& mutex) {
  SDL_WaitCondition(detail::sdl(handle), detail::sdl(mutex.handle));
}
bool CondVar::wait_timeout(Mutex& mutex, i32 timeout_ms) {
  return SDL_WaitConditionTimeout(detail::sdl(handle), detail::sdl(mutex.handle), timeout_ms);
}
void CondVar::signal() { SDL_SignalCondition(detail::sdl(handle)); }
void CondVar::broadcast() { SDL_BroadcastCondition(detail::sdl(handle)); }

Semaphore Semaphore::create(u32 initial_value) {
  Semaphore s;
  s.handle = reinterpret_cast<SemaphoreHandle*>(SDL_CreateSemaphore(initial_value));
  OAT_CHECK(s.handle != nullptr);
  return s;
}
void Semaphore::destroy() {
  SDL_DestroySemaphore(detail::sdl(handle));
  handle = nullptr;
}
void Semaphore::wait() { SDL_WaitSemaphore(detail::sdl(handle)); }
bool Semaphore::try_wait() { return SDL_TryWaitSemaphore(detail::sdl(handle)); }
bool Semaphore::wait_timeout(i32 timeout_ms) {
  return SDL_WaitSemaphoreTimeout(detail::sdl(handle), timeout_ms);
}
void Semaphore::signal() { SDL_SignalSemaphore(detail::sdl(handle)); }

u32 core_count() {
  int n = SDL_GetNumLogicalCPUCores();
  return n > 0 ? static_cast<u32>(n) : 1;
}

u64 current_thread_id() { return SDL_GetCurrentThreadID(); }

} // namespace oat::os
