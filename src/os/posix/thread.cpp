#include "posix_internal.h"

#include <cerrno>
#include <ctime>
#include <pthread.h>
#include <unistd.h>

#if !defined(__APPLE__)
#  include <sys/syscall.h>
#endif

namespace oat::os {

struct ThreadHandle {
  pthread_t thread;
  Thread::Fn fn;
  void* ctx;
  char* name; // stored right after this struct
  usize size;  // of the whole block
};

struct MutexHandle {
  pthread_mutex_t mutex;
};

struct CondVarHandle {
  pthread_cond_t cond;
};

struct SemaphoreHandle {
  pthread_mutex_t mutex;
  pthread_cond_t cond;
  u32 count;
};

template <class T>
static T* new_handle() {
  Allocator h = heap();
  return static_cast<T*>(h.alloc(sizeof(T), alignof(T)));
}

template <class T>
static void free_handle(T* p) {
  Allocator h = heap();
  h.free(p, sizeof(T));
}

static void* thread_entry(void* data) {
  ThreadHandle* t = static_cast<ThreadHandle*>(data);
  // Both systems refuse a name that is too long instead of cutting it:
  // Linux past 15 bytes, macOS past 63.
#if defined(__APPLE__)
  char short_name[64];
#else
  char short_name[16];
#endif
  usize n = std::strlen(t->name);
  if (n > sizeof(short_name) - 1) {
    n = sizeof(short_name) - 1;
    while (n > 0 && (static_cast<u8>(t->name[n]) & 0xc0) == 0x80) --n; // not inside a UTF-8 character
  }
  std::memcpy(short_name, t->name, n);
  short_name[n] = '\0';
#if defined(__APPLE__)
  pthread_setname_np(short_name); // macOS can only name the calling thread
#else
  pthread_setname_np(pthread_self(), short_name);
#endif
  i32 status = t->fn(t->ctx);
  return reinterpret_cast<void*>(static_cast<intptr_t>(status));
}

Result<Thread> Thread::start(const char* name, Fn fn, void* ctx) {
  if (!name) name = "";
  usize name_size = std::strlen(name) + 1;
  usize size = sizeof(ThreadHandle) + name_size;
  Allocator h = heap();
  ThreadHandle* t = static_cast<ThreadHandle*>(h.alloc(size, alignof(ThreadHandle)));
  t->fn = fn;
  t->ctx = ctx;
  t->name = reinterpret_cast<char*>(t + 1);
  t->size = size;
  std::memcpy(t->name, name, name_size);
  int error = pthread_create(&t->thread, nullptr, thread_entry, t);
  if (error != 0) {
    h.free(t, size);
    return detail::fail_errno(error);
  }
  Thread out;
  out.handle = t;
  return out;
}

i32 Thread::join() {
  OAT_ASSERT(handle != nullptr);
  void* status = nullptr;
  pthread_join(handle->thread, &status);
  Allocator h = heap();
  h.free(handle, handle->size);
  handle = nullptr;
  return static_cast<i32>(reinterpret_cast<intptr_t>(status));
}

const char* Thread::name() const { return handle ? handle->name : ""; }

Mutex Mutex::create() {
  Mutex m;
  m.handle = new_handle<MutexHandle>();
  OAT_CHECK(pthread_mutex_init(&m.handle->mutex, nullptr) == 0);
  return m;
}
void Mutex::destroy() {
  if (!handle) return;
  pthread_mutex_destroy(&handle->mutex);
  free_handle(handle);
  handle = nullptr;
}
void Mutex::lock() { pthread_mutex_lock(&handle->mutex); }
bool Mutex::try_lock() { return pthread_mutex_trylock(&handle->mutex) == 0; }
void Mutex::unlock() { pthread_mutex_unlock(&handle->mutex); }

// Condition variables measure timeouts on the monotonic clock, so setting the
// system time does not stretch or cut a wait.
static void init_cond(pthread_cond_t* cond) {
#if defined(__APPLE__)
  OAT_CHECK(pthread_cond_init(cond, nullptr) == 0); // timed waits are relative there
#else
  pthread_condattr_t attr;
  pthread_condattr_init(&attr);
  pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
  OAT_CHECK(pthread_cond_init(cond, &attr) == 0);
  pthread_condattr_destroy(&attr);
#endif
}

// Waits until signalled or until now_ns() reaches `deadline`. False if the
// deadline has passed.
static bool cond_wait_until(pthread_cond_t* cond, pthread_mutex_t* mutex, u64 deadline) {
  u64 now = now_ns();
  if (now >= deadline) return false;
#if defined(__APPLE__)
  u64 left = deadline - now;
  timespec rel;
  rel.tv_sec = static_cast<time_t>(left / 1000000000);
  rel.tv_nsec = static_cast<long>(left % 1000000000);
  return pthread_cond_timedwait_relative_np(cond, mutex, &rel) != ETIMEDOUT;
#else
  timespec abs; // now_ns() is CLOCK_MONOTONIC, the clock the condition uses
  abs.tv_sec = static_cast<time_t>(deadline / 1000000000);
  abs.tv_nsec = static_cast<long>(deadline % 1000000000);
  return pthread_cond_timedwait(cond, mutex, &abs) != ETIMEDOUT;
#endif
}

static u64 deadline_after_ms(i32 timeout_ms) {
  return now_ns() + static_cast<u64>(timeout_ms) * 1000000;
}

CondVar CondVar::create() {
  CondVar c;
  c.handle = new_handle<CondVarHandle>();
  init_cond(&c.handle->cond);
  return c;
}
void CondVar::destroy() {
  if (!handle) return;
  pthread_cond_destroy(&handle->cond);
  free_handle(handle);
  handle = nullptr;
}
void CondVar::wait(Mutex& mutex) { pthread_cond_wait(&handle->cond, &mutex.handle->mutex); }
bool CondVar::wait_timeout(Mutex& mutex, i32 timeout_ms) {
  if (timeout_ms < 0) {
    wait(mutex);
    return true;
  }
  return cond_wait_until(&handle->cond, &mutex.handle->mutex, deadline_after_ms(timeout_ms));
}
void CondVar::signal() { pthread_cond_signal(&handle->cond); }
void CondVar::broadcast() { pthread_cond_broadcast(&handle->cond); }

// A counter under a mutex: macOS has no unnamed POSIX semaphores, so both
// platforms use this.
Semaphore Semaphore::create(u32 initial_value) {
  Semaphore s;
  s.handle = new_handle<SemaphoreHandle>();
  OAT_CHECK(pthread_mutex_init(&s.handle->mutex, nullptr) == 0);
  init_cond(&s.handle->cond);
  s.handle->count = initial_value;
  return s;
}
void Semaphore::destroy() {
  if (!handle) return;
  pthread_cond_destroy(&handle->cond);
  pthread_mutex_destroy(&handle->mutex);
  free_handle(handle);
  handle = nullptr;
}
void Semaphore::wait() {
  pthread_mutex_lock(&handle->mutex);
  while (handle->count == 0) pthread_cond_wait(&handle->cond, &handle->mutex);
  --handle->count;
  pthread_mutex_unlock(&handle->mutex);
}
bool Semaphore::try_wait() { return wait_timeout(0); }
bool Semaphore::wait_timeout(i32 timeout_ms) {
  if (timeout_ms < 0) {
    wait();
    return true;
  }
  u64 deadline = deadline_after_ms(timeout_ms);
  pthread_mutex_lock(&handle->mutex);
  bool got = true;
  while (handle->count == 0 && got) got = cond_wait_until(&handle->cond, &handle->mutex, deadline);
  got = handle->count > 0;
  if (got) --handle->count;
  pthread_mutex_unlock(&handle->mutex);
  return got;
}
// Signals before it unlocks. The other order would touch the semaphore after
// a waiter can have returned, and a waiter may destroy it as soon as it does.
void Semaphore::signal() {
  pthread_mutex_lock(&handle->mutex);
  ++handle->count;
  pthread_cond_signal(&handle->cond);
  pthread_mutex_unlock(&handle->mutex);
}

u32 core_count() {
  long n = sysconf(_SC_NPROCESSORS_ONLN);
  return n > 0 ? static_cast<u32>(n) : 1;
}

u64 current_thread_id() {
#if defined(__APPLE__)
  u64 id = 0;
  pthread_threadid_np(nullptr, &id);
  return id;
#else
  return static_cast<u64>(syscall(SYS_gettid)); // the id debuggers and profilers show
#endif
}

} // namespace oat::os
