// What the posix backend has to get right beyond the shared OS tests, which
// run against every backend and so cannot ask for anything POSIX-specific.
#include "test.h"

#include <oat/oat.h>
#include <oat/os.h>
#include <oat/posix.h>

#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <pthread.h>
#include <string>
#include <unistd.h>

using namespace oat;

// Found in review: signal() unlocked before it signalled, so it touched the
// semaphore after a waiter could have returned and destroyed it. TSan reports
// the old order here on every run.
TEST(posix_semaphore_destroyed_by_waiter) {
  for (u32 round = 0; round < 2000; ++round) {
    os::Semaphore done = os::Semaphore::create(0);
    Result<os::Thread> t = os::Thread::start(
        "signaller",
        [](void* ctx) -> i32 {
          static_cast<os::Semaphore*>(ctx)->signal();
          return 0;
        },
        &done);
    CHECK(t.has_value());
    if (!t) break;
    os::Semaphore local = done; // the signaller keeps using `done`'s handle
    local.wait();
    local.destroy();
    CHECK(t->join() == 0);
  }
}

// Found in review: macOS refuses a name of 64 bytes or more, so a long name
// left the thread unnamed there. Each system gets as much of the name as it
// accepts.
TEST(posix_thread_long_name_is_cut) {
  // 69 bytes; U+00E9 straddles byte 15 and U+20AC byte 63.
  std::string name = "worker-thread-\xc3\xa9" + std::string(46, 'x') + "\xe2\x82\xac" + "tail";
  CHECK(name.size() == 69);
  struct Seen {
    char name[128] = {};
    int error = -1;
  } seen;
  Result<os::Thread> t = os::Thread::start(
      name.c_str(),
      [](void* ctx) -> i32 {
        Seen* s = static_cast<Seen*>(ctx);
        s->error = pthread_getname_np(pthread_self(), s->name, sizeof(s->name));
        return 0;
      },
      &seen);
  CHECK(t.has_value());
  if (!t) return;
  CHECK(std::string(t->name()) == name); // oat keeps the whole name
  CHECK(t->join() == 0);
  CHECK(seen.error == 0);
#if defined(__APPLE__)
  CHECK(std::string(seen.name) == name.substr(0, 62)); // 63 would cut U+20AC in two
#else
  CHECK(std::string(seen.name) == name.substr(0, 14)); // 15 would cut U+00E9 in two
#endif
}

// Found in review: list_dir turned a backslash in a file name into '/', a
// name that does not exist.
TEST(posix_list_dir_keeps_backslash) {
  Allocator h = heap();
  Arena arena = Arena::create(h);
  Allocator a = arena.allocator();
  std::string dir = std::string(os::exe_dir()) + "oat_tmp_posix_names";
  // Sorted, as list_dir returns them. Every one is an ordinary name here.
  const char* const names[] = {" leading space", "\\front", "a b", "a\\b.txt", "back\\",
                               "caf\xc3\xa9", "quote\"'", "tab\there"};
  const u32 count = sizeof(names) / sizeof(names[0]);
  for (const char* name : names) (void)::unlink((dir + "/" + name).c_str());
  (void)::rmdir(dir.c_str());
  CHECK(os::create_dirs(dir).has_value());
  for (const char* name : names) {
    int fd = ::open((dir + "/" + name).c_str(), O_CREAT | O_WRONLY, 0600);
    CHECK(fd >= 0);
    if (fd >= 0) ::close(fd);
  }

  Result<Array<os::DirEntry>> entries = os::list_dir(dir, a);
  CHECK(entries.has_value() && entries->len == count);
  if (entries && entries->len == count) {
    for (u32 i = 0; i < count; ++i) {
      CHECK((*entries)[i].name == names[i]);
      CHECK((*entries)[i].kind == os::PathKind::File);
      // The name as listed reaches the file when it is given as it is.
      std::string listed = dir + "/" + std::string((*entries)[i].name);
      CHECK(os::exists(listed));
      CHECK(os::remove(listed).has_value());
    }
  }
  CHECK(os::remove(dir).has_value());
  arena.destroy();
}

// Found in review: on macOS the home directory came from getpwuid, whose
// answer lives in storage all threads share.
TEST(posix_user_data_dir_from_threads) {
  struct Worker {
    char dir[512] = {};
    bool ok = false;
  };
  auto run = [](void* ctx) -> i32 {
    Worker* w = static_cast<Worker*>(ctx);
    Allocator h = heap();
    Arena arena = Arena::create(h);
    Allocator a = arena.allocator();
    for (u32 i = 0; i < 200; ++i) {
      Result<Str> dir = os::user_data_dir("oat-tests", "oat-posix-threads", a);
      w->ok = dir.has_value() && dir->size() < sizeof(w->dir);
      if (!w->ok) break;
      std::memcpy(w->dir, dir->data(), dir->size());
      w->dir[dir->size()] = '\0';
    }
    arena.destroy();
    return 0;
  };
  Worker workers[4];
  os::Thread threads[4];
  for (u32 i = 0; i < 4; ++i) {
    Result<os::Thread> t = os::Thread::start("data-dir", run, &workers[i]);
    CHECK(t.has_value());
    if (!t) return;
    threads[i] = *t;
  }
  for (os::Thread& t : threads) CHECK(t.join() == 0);
  for (const Worker& w : workers) CHECK(w.ok && std::strcmp(w.dir, workers[0].dir) == 0);

  Str dir(workers[0].dir);
  if (workers[0].ok && !dir.empty()) {
    Str app_dir = dir.substr(0, dir.size() - 1);
    CHECK(os::remove(app_dir).has_value());
    (void)os::remove(os::parent(app_dir)); // fails harmlessly if other things are kept there
  }
}
