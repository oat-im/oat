#include "posix_internal.h"

#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <sys/stat.h>
#include <unistd.h>

#if defined(__APPLE__)
#  include <mach-o/dyld.h>
#  include <pwd.h>
#endif

namespace oat::os {

namespace fs = std::filesystem;

// std::filesystem::path takes a std::string_view and copies it.
static fs::path fs_path(Str s) { return fs::path(s); }

static PathKind fs_kind(fs::file_type type) {
  switch (type) {
    case fs::file_type::regular: return PathKind::File;
    case fs::file_type::directory: return PathKind::Directory;
    default: return PathKind::Other;
  }
}

Result<PathInfo> path_info(Str path) {
  fs::path p = fs_path(path);
  std::error_code ec;
  fs::file_status status = fs::status(p, ec);
  if (ec) return detail::fail_errno(ec);
  PathInfo out;
  out.kind = fs_kind(status.type());
  out.size = 0;
  if (out.kind == PathKind::File) {
    std::uintmax_t size = fs::file_size(p, ec);
    if (ec) return detail::fail_errno(ec);
    out.size = static_cast<u64>(size);
  }
  fs::file_time_type modified = fs::last_write_time(p, ec);
  if (ec) return detail::fail_errno(ec);
  auto since_epoch = std::chrono::file_clock::to_sys(modified).time_since_epoch();
  out.modified_ns =
      static_cast<i64>(std::chrono::duration_cast<std::chrono::nanoseconds>(since_epoch).count());
  return out;
}

bool exists(Str path) {
  std::error_code ec;
  return fs::exists(fs_path(path), ec);
}

Result<Array<DirEntry>> list_dir(Str path, Allocator& a) {
  Array<DirEntry> entries;
  std::error_code ec;
  fs::directory_iterator it(fs_path(path), ec);
  for (fs::directory_iterator end; !ec && it != end; it.increment(ec)) {
    DirEntry entry;
    std::error_code kind_ec;
    entry.kind = fs_kind(it->status(kind_ec).type()); // follows links, like path_info
    // The name as the system has it: a backslash is an ordinary character in
    // a file name here, so it is not turned into a separator.
    fs::path name = it->path().filename();
    char* copy = static_cast<char*>(a.alloc(name.native().size() + 1, 1));
    std::memcpy(copy, name.c_str(), name.native().size() + 1);
    entry.name = Str(copy, name.native().size());
    entries.push(entry, a);
  }
  if (ec) {
    for (DirEntry& e : entries) a.free(const_cast<char*>(e.name.data()), e.name.size() + 1);
    entries.free(a);
    return detail::fail_errno(ec);
  }
  oat::sort(entries.span(), [](const DirEntry& x, const DirEntry& y) { return x.name < y.name; });
  return entries;
}

Result<void> create_dirs(Str path) {
  fs::path p = fs_path(path);
  std::error_code ec;
  fs::create_directories(p, ec);
  if (!ec) return {};
  std::error_code kind_ec;
  if (fs::exists(p, kind_ec) && !fs::is_directory(p, kind_ec)) {
    detail::set_error_text(ec.message().c_str());
    return err(Error::AlreadyExists); // something that is not a directory is in the way
  }
  return detail::fail_errno(ec);
}

Result<void> remove(Str path) {
  std::error_code ec;
  fs::remove(fs_path(path), ec); // nothing there is not an error
  if (!ec || ec == std::errc::not_a_directory) return {};
  return detail::fail_errno(ec);
}

Result<void> rename(Str from, Str to) {
  std::error_code ec;
  fs::rename(fs_path(from), fs_path(to), ec);
  if (ec) return detail::fail_errno(ec);
  return {};
}

Str exe_dir() {
  struct Cached {
    char text[PATH_MAX + 1];
    usize len = 0;
    Cached() {
#if defined(__APPLE__)
      char raw[PATH_MAX];
      uint32_t size = sizeof(raw);
      if (_NSGetExecutablePath(raw, &size) != 0 || !realpath(raw, text)) return;
      usize n = std::strlen(text);
#else
      ssize_t got = readlink("/proc/self/exe", text, sizeof(text) - 1);
      if (got <= 0) return;
      usize n = static_cast<usize>(got);
#endif
      while (n > 0 && text[n - 1] != '/') --n; // keep the directory and its '/'
      text[n] = '\0';
      len = n;
    }
  };
  static const Cached cached; // initialized once, thread-safely
  return Str(cached.text, cached.len);
}

// The same directory SDL_GetPrefPath gives, created the same way.
Result<Str> user_data_dir(Str org, Str app, Allocator& a) {
  Allocator h = heap();
  StrBuf dir;
#if defined(__APPLE__)
  // Foundation, which SDL asks, takes the home directory from the user
  // database rather than from $HOME. getpwuid_r, because getpwuid answers in
  // storage every thread shares.
  passwd entry;
  passwd* user = nullptr;
  char strings[4096];
  if (getpwuid_r(getuid(), &entry, strings, sizeof(strings), &user) != 0) user = nullptr;
  const char* home = user ? user->pw_dir : std::getenv("HOME");
  if (!home || !*home) return detail::fail(Error::NotFound, "no home directory");
  dir.append(home, h);
  dir.append("/Library/Application Support/", h);
#else
  const char* base = std::getenv("XDG_DATA_HOME");
  const char* rest = "/";
  if (!base || !*base) {
    base = std::getenv("HOME");
    rest = "/.local/share/";
  }
  if (!base || !*base)
    return detail::fail(Error::NotFound, "neither XDG_DATA_HOME nor HOME is set");
  dir.append(base, h);
  if (dir.view().back() == '/') ++rest;
  dir.append(rest, h);
#endif
  if (!org.empty()) {
    dir.append(org, h);
    dir.append("/", h);
  }
  dir.append(app, h);
  dir.append("/", h);

  // Every missing component is created with mode 0700, as SDL does.
  for (usize i = 1; i < dir.len; ++i) {
    if (dir.data[i] != '/') continue;
    dir.data[i] = '\0';
    bool made = mkdir(dir.data, 0700) == 0 || errno == EEXIST;
    int error = errno;
    dir.data[i] = '/';
    if (!made) {
      dir.free(h);
      return detail::fail_errno(error);
    }
  }
  Str out = detail::copy_path(dir.view(), a);
  dir.free(h);
  return out;
}

} // namespace oat::os
