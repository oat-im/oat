# Files, paths and time

Read and write whole files safely, walk folders, build paths that work on every system, and read the clock.

This chapter builds a program that keeps a save file and a backup of every earlier save, then goes through the calls it used. It assumes a backend is set up as in [Choosing a backend](01-backends.md).

## A save file with backups

The build file is the one from [Choosing a backend](01-backends.md), with `os-hello` changed to `os-save`:

```cmake file=os-save/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(os_save LANGUAGES CXX)

include(FetchContent)
if(WIN32)
  set(OAT_BUILD_OS ON)
else()
  set(OAT_BUILD_OS OFF)
  set(OAT_BUILD_POSIX ON)
endif()
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(os-save src/main.cpp)
oat_use(os-save os LINT src)
```

The program loads a level number from `saves/slot1.sav`, "plays" by adding one, and saves. Before it overwrites a save it writes the old one to `saves/backup/`, under a name with the date and time in it. When you run it with any argument, it deletes the whole `saves` folder.

```cpp file=os-save/src/main.cpp
using namespace oat;

// A whole file as text. The bytes live in `a`.
static Result<Str> read_text(Str path, Allocator& a) {
  OAT_TRY(bytes, os::read_entire_file(path, a));
  return Str(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

// "backup/level2-20261207-141503.sav": the level, then the date and the time.
static Result<Str> backup_name(u32 level, Allocator& a) {
  OAT_TRY(t, os::to_calendar(os::wall_clock()));
  StrBuf name;
  name.appendf(a, "backup/level%u-%04d%02d%02d-%02d%02d%02d.sav", level, t.year,
               t.month, t.day, t.hour, t.minute, t.second);
  return name.view();
}

static Result<void> play(Str dir, Allocator& a) {
  Str save = os::join(dir, "slot1.sav", a);
  u32 level = 1;

  Result<Str> old = read_text(save, a);
  if (old) {
    OAT_TRY(n, parse_int(trim(*old)));
    level = static_cast<u32>(n);
    print("loaded level %u\n", level);
    OAT_TRY(name, backup_name(level, a));
    OAT_TRY_VOID(os::create_dirs(os::join(dir, "backup", a)));
    OAT_TRY_VOID(os::write_entire_file(os::join(dir, name, a), *old));
  } else if (old.error() == Error::NotFound) {
    print("no save yet: starting at level 1\n");
  } else {
    return err(old.error());
  }

  level += 1;   // the game
  StrBuf text;
  text.appendf(a, "%u\n", level);
  OAT_TRY_VOID(os::create_dirs(dir));
  OAT_TRY_VOID(os::write_entire_file(save, text.view()));
  print("saved level %u; saves/ holds:\n", level);

  OAT_TRY(entries, os::list_dir(dir, a));
  for (const os::DirEntry& e : entries) {
    bool folder = e.kind == os::PathKind::Directory;
    print("  %s%s\n", e.name, folder ? "/" : "");
  }
  return {};
}

// Deletes a folder and what is in it, and counts the files.
static Result<u32> remove_folder(Str dir, Allocator& a) {
  OAT_TRY(entries, os::list_dir(dir, a));
  u32 files = 0;
  for (const os::DirEntry& e : entries) {
    Str path = os::join(dir, e.name, a);
    if (e.kind == os::PathKind::Directory) {
      OAT_TRY(inside, remove_folder(path, a));
      files += inside;
    } else {
      OAT_TRY_VOID(os::remove(path));
      files += 1;
    }
  }
  OAT_TRY_VOID(os::remove(dir));   // empty now
  return files;
}

int main(int argc, char**) {
  Allocator h = heap();
  Arena arena = Arena::create(h);
  OAT_DEFER(arena.destroy());
  Allocator a = arena.allocator();

  Str dir = os::join(os::exe_dir(), "saves", a);
  Result<void> done;
  if (argc > 1) {
    Result<u32> files = remove_folder(dir, a);
    if (files) print("removed saves/ and the %u files in it\n", *files);
    else done = err(files.error());
  } else {
    done = play(dir, a);
  }
  if (!done) {
    Str why = os::last_error_text();
    print("failed: %s (%s)\n", error_name(done.error()), why);
    return 1;
  }
  return 0;
}
```

Run it three times, then clean up:

```console run=os-save
$ ./build/os-save
no save yet: starting at level 1
saved level 2; saves/ holds:
  slot1.sav
$ ./build/os-save
loaded level 2
saved level 3; saves/ holds:
  backup/
  slot1.sav
$ ./build/os-save
loaded level 3
saved level 4; saves/ holds:
  backup/
  slot1.sav
$ ./build/os-save clear
removed saves/ and the 3 files in it
```

Every piece of memory the program asks for comes from one arena that `main` destroys on the way out, which is why there is no `free` anywhere in it. File functions return paths, lists and file contents, and an arena frees all of them together.

## Where the file is

`os::exe_dir()` is the folder the program itself is in, ending in `/`. Inside a macOS `.app` bundle the `sdl3` backend returns the bundle's `Resources` folder instead. The program builds every path from `os::exe_dir()`, so it finds `saves/` wherever it is started from.

A relative path such as `"saves/slot1.sav"` is looked up in the *working directory*: the folder the terminal was in, or whatever the editor's Run button chose. Looking in the working directory is the usual reason a file "is not there" when it plainly is. Start from `exe_dir()` for files that ship with the program. An installed program is often not allowed to write next to itself, so its saves and settings start from `os::user_data_dir("studio", "game", a)`: it creates a per-user folder and returns its path as a `Result<Str>` (`$XDG_DATA_HOME/studio/game/`, by default `~/.local/share/studio/game/`, on Linux, `~/Library/Application Support/studio/game/` on macOS). The program above keeps its saves beside the executable only so that you can see them in the build folder.

Paths are UTF-8 text with `/` between the parts, on Windows too. The path helpers only cut and join strings; none of them touches the disk:

| Call | Result |
| --- | --- |
| `os::join("saves", "slot1.sav", a)` | `saves/slot1.sav`, with no doubled `/`. Allocates. |
| `os::normalize("a/./b/../c", a)` | `a/c`. Also turns `\` into `/`. Allocates. |
| `os::parent("a/b/c.txt")` | `a/b` |
| `os::filename("a/b/c.txt")` | `c.txt` |
| `os::stem("a/b.tar.gz")` | `b.tar` |
| `os::extension("a/b.tar.gz")` | `.gz` |
| `os::is_absolute("/usr/bin")` | `true` |

## Reading a whole file

`os::read_entire_file(path, a)` opens the file, allocates a block from `a`, reads everything and closes the file. The `Span<u8>` it returns is the bytes. One extra zero byte follows them, so a text file can be handed to C functions as it is.

That extra byte matters when you free the block by hand, because an allocator must be told the size it gave out:

```cpp
Result<Span<u8>> bytes = os::read_entire_file("settings.txt", h);
if (!bytes) return;
// ... use bytes->data() and bytes->size() ...
h.free(bytes->data(), bytes->size() + 1);   // + 1 for the zero byte
```

With an arena there is nothing to remember, which is how `read_text` above gets away with one line. Its `reinterpret_cast` copies nothing: it tells the compiler to read the same bytes as characters.

## Writing a whole file safely

`os::write_entire_file(path, text)` does not write into the file at `path`. It writes a new file next to it, `<path>.tmp`, forces that file onto the disk, and then renames it over the old one. It takes text as a `Str` or bytes as a `Span<const u8>`.

![Three steps. First the new contents are written to slot1.sav.tmp while slot1.sav still holds the old save. Then the temporary file is forced to disk. Last, the temporary file is renamed over slot1.sav. A power cut at any step leaves slot1.sav holding either the whole old save or the whole new one.](../../images/guide/os-atomic-write.svg "`write_entire_file`: the name `slot1.sav` always points at a complete file.")

A program that writes straight into the save can be stopped half-way, by a crash or a power cut, and the player's only save is then half a file. With the rename, the path holds the complete old contents or the complete new ones and never anything in between. The most a crash leaves behind is the `.tmp` file, which the next save overwrites.

The price is the step in the middle: forcing data to disk waits for the drive, which can take many milliseconds.

`write_entire_file` returns a `Result<void>`, and ignoring it is how a full disk goes unnoticed. GCC warns:

```console
warning: ignoring return value of 'oat::Result<void>
oat::os::write_entire_file(oat::Str, oat::Str)', declared with attribute
'nodiscard' [-Wunused-result]
```

## A file a piece at a time

For a file too large to hold in memory, or one you add to as you go, open it:

```cpp decl
static Result<u64> count_lines(Str path) {
  OAT_TRY(file, os::File::open(path, os::OpenMode::Read));
  u8 buffer[4096];
  u64 lines = 0;
  for (;;) {
    Result<usize> got = file.read(buffer);
    if (!got && got.error() == Error::EndOfStream) break;
    if (!got) {
      (void)file.close();
      return err(got.error());
    }
    for (usize i = 0; i < *got; ++i) lines += buffer[i] == '\n';
  }
  OAT_TRY_VOID(file.close());
  return lines;
}
```

`read` returns how many bytes it got, which can be fewer than the buffer holds, and fails with `EndOfStream` once nothing is left: the end of the file is an error code, not a zero. `write` writes everything or fails. A `File` has no destructor, so every path out of the function closes it.

| `OpenMode` | The file |
| --- | --- |
| `Read` | must exist |
| `Write` | is created, or emptied if it exists |
| `Append` | is created if missing; every write goes to the end |
| `ReadWrite` | must exist; contents are kept |

`seek`, `size` and `flush` (which forces the data to disk, slowly) complete the set.

## Folders

| Call | What it does |
| --- | --- |
| `os::exists(path)` | `true` if something is there. |
| `os::path_info(path)` | Kind (`File`, `Directory`, `Other`), size and modified time. `NotFound` if nothing is there. |
| `os::list_dir(path, a)` | The entries, sorted by name. The array and the names come from `a`: use an arena. |
| `os::create_dirs(path)` | Creates the folder and any missing parents. Succeeds if it exists. |
| `os::remove(path)` | Deletes a file or an *empty* folder. Succeeds if nothing is there. |
| `os::rename(from, to)` | Moves or renames, replacing `to`. Both on the same drive. |

There is no "delete this folder and everything in it": `remove_folder` in the program is that function, and it is ten lines so that deleting a tree is something you wrote on purpose.

## Two clocks

`os::now_ns()` counts nanoseconds from an arbitrary start and never goes backwards. Subtract two readings to time something or to pace a frame; the number means nothing as a date. `os::sleep_ns(ns)` waits for `ns` nanoseconds.

`os::wall_clock()` is the date and time, in nanoseconds since 1970. It can jump when the system clock is set, so never measure with it. `os::to_calendar` splits it into year, month, day, hour, minute and second, in local time by default. `backup_name` in the program uses it to put the date and time in the backup's name.

```cpp
u64 start = os::now_ns();
os::sleep_ns(16 * 1000 * 1000);                  // about one frame at 60 a second
f64 seconds = static_cast<f64>(os::now_ns() - start) / 1e9;
```

## When not to use the whole-file calls

`read_entire_file` holds the whole file in memory at once, and `write_entire_file` waits for the drive on every call. Both are right for a save, a settings file or a level. For a log you add to as the program runs, or a file measured in gigabytes, open a `File` and work a piece at a time.

## In short

| You want | Write |
| --- | --- |
| A file's contents | `os::read_entire_file(path, arena_allocator)` |
| To replace a save or a settings file | `os::write_entire_file(path, text)`: slow and safe |
| To stream, append or patch | `os::File::open(path, mode)`, then `read`, `write`, `close` |
| A path that works from any working directory | `os::join(os::exe_dir(), "data/level1.txt", a)` |
| A place for a user's saves | `os::user_data_dir(org, app, a)` |
| What a folder holds | `os::list_dir(path, a)` |
| To measure time | `os::now_ns()` twice, and subtract |
| The date | `os::to_calendar(os::wall_clock())` |

---

Next: [Threads and jobs](03-threads-and-jobs.md)
