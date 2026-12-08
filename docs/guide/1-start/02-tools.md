# Install the tools

Get a C++23 compiler, CMake 3.29 or newer and Git onto your machine, and check that each one is new enough.

oat is written in C++23, the 2023 edition of the language, and needs tools recent enough to know it. Most first-day trouble is a tool that is one version too old, so this chapter is mostly about checking. If the three checks below pass on your machine already, skip to [Your first project](03-first-project.md).

## Four tools

![Four tools in a row. CMake reads CMakeLists.txt and has Git download oat. The build tool then runs the compiler on each source file, and the result is the program.](../../images/guide/start-toolchain.svg "Two commands drive all four tools: the first plans the build, the second carries it out.")

| Tool | Oldest version | What it does |
| --- | --- | --- |
| A C++ compiler | The versions in [Where it runs](01-what-is-oat.md#where-it-runs) | Turns each `.cpp` file into machine code, and links the pieces into a program. |
| CMake | 3.29 | Reads a file called `CMakeLists.txt` that describes your project, works out what has to be compiled and in what order, and hands that plan to a build tool. |
| Git | any | CMake uses it to download oat. You do not need to know Git to follow this guide. |
| A build tool | any | Runs the compiler, file by file: Make on Linux and macOS, MSBuild with Visual Studio. The installation steps below include it. Ninja is an optional replacement. |

You never run the compiler yourself in these guides. You run `cmake`, and it runs the rest.

## Check what you have

Open a terminal, the window you type commands into (on Windows, PowerShell), and ask each tool for its version. This is what a machine that is ready looks like:

```console
$ cmake --version
cmake version 3.31.6

CMake suite maintained and supported by Kitware (kitware.com/cmake).
$ git --version
git version 2.43.0
$ g++ --version
g++ (Ubuntu 14.2.0-4ubuntu2~24.04.1) 14.2.0
Copyright (C) 2024 Free Software Foundation, Inc.
```

Your numbers will differ. The tools are new enough when:

- `cmake` says 3.29 or higher.
- `git` says anything at all.
- The compiler says at least the version in [the table of compilers](01-what-is-oat.md#where-it-runs). On macOS the command is `clang++ --version`, and the line to read starts with `Apple clang version`. Visual Studio shows its version in the Visual Studio Installer and under Help, About.

A reply of `command not found` (or, on Windows, `is not recognized`) means the tool is not installed, or the terminal was opened before it was.

## Install what is missing

<details>
<summary>On Ubuntu and Debian</summary>

```bash
sudo apt install g++ make cmake git ninja-build
```

Then run the checks again. On Ubuntu 24.04 the `cmake` and `g++` checks fail; [Ubuntu 24.04: two tools are one version short](#ubuntu-2404-two-tools-are-one-version-short) fixes them.

</details>

<details>
<summary>On Fedora and Arch</summary>

```bash
sudo dnf install gcc-c++ make cmake git ninja-build     # Fedora
sudo pacman -S gcc make cmake git ninja                 # Arch
```

Both distributions move quickly, and a current release has new enough versions. Run the checks to be sure.

</details>

<details>
<summary>On macOS</summary>

Apple's compiler and Git come with the Command Line Tools:

```bash
xcode-select --install
```

CMake does not come with them. Install it with [Homebrew](https://brew.sh):

```bash
brew install cmake ninja
```

If `clang++ --version` reports an Apple Clang older than 21, update Xcode or the Command Line Tools through Software Update.

</details>

<details>
<summary>On Windows</summary>

Install [Visual Studio 2022](https://visualstudio.microsoft.com/downloads/) (the Community edition is free) and, when the installer asks what you want, tick the workload **Desktop development with C++**. That workload holds the compiler and the build tool. An existing installation is brought up to date from the Visual Studio Installer; it has to be 17.8 or newer.

Git and CMake are one command each in PowerShell:

```powershell
winget install --id Git.Git -e
winget install --id Kitware.CMake -e
```

Open a new PowerShell window afterwards, so that it sees the new commands, and run `cmake --version` and `git --version`.

</details>

## Ubuntu 24.04: two tools are one version short

Ubuntu 24.04 is common on laptops and in the Windows Subsystem for Linux. Its `cmake` package is 3.28 and its `g++` is GCC 13, and both are too old for oat.

The old CMake stops every oat project with an error at its first line:

```console
$ cmake -S . -B build
CMake Error at CMakeLists.txt:1 (cmake_minimum_required):
  CMake 3.29 or higher is required.  You are running version 3.28.3
```

The old compiler gives no error: GCC 13 gets through a small program without complaint, but it is older than the oldest supported GCC. Install GCC 14 next to it, and a current CMake for your user:

```bash
sudo apt install g++-14 make git ninja-build pipx
pipx install cmake
pipx ensurepath
```

`pipx` installs the copy of CMake that its makers publish for Python's package index. Kitware, the company that makes CMake, also publishes current versions in its own [APT repository](https://apt.kitware.com). Open a new terminal, and `cmake --version` reports the new version. If it still says 3.28, Ubuntu's own package is being found first: remove it with `sudo apt remove cmake` and open another terminal.

`g++-14` is now installed, but `g++` still means GCC 13, so the first time you run `cmake -S . -B build` in a project, a step called *configuring*, tell CMake which compiler to use. You will have a project to run it in by the end of [the next chapter](03-first-project.md):

```bash
cmake -S . -B build -DCMAKE_CXX_COMPILER=g++-14
```

CMake remembers the choice for that folder. Its first line of output says what it picked, and that is the line to look at:

```console
-- The CXX compiler identification is GNU 14.2.0
```

Clang works the same way: run `sudo apt install clang-19`, then pass `-DCMAKE_CXX_COMPILER=clang++-19`. Clang 18 is too old, and says so on oat's first header with `no template named 'expected' in namespace 'std'`.

> [!TIP]
> Wherever these guides say `cmake -S . -B build`, add your `-DCMAKE_CXX_COMPILER=...` if your default compiler is not the one you want. It is only needed the first time, or after you delete the `build` folder.

## Ninja, if you like

Ninja is a build tool that does the same job as Make with less on the screen. If you installed it, ask for it on the configuring command:

```bash
cmake -S . -B build -G Ninja
```

A build folder keeps the tool it was configured with, so delete `build` before you switch. Nothing in the guides depends on Ninja. The build logs shown in them are Make's, which is what you get on Linux and macOS when you do not ask for anything; Ninja prints `[3/8]` where Make prints `[ 37%]`.

## An editor

Any editor will do, and everything in these guides is run from a terminal. Three editors understand a CMake project without further setup: Visual Studio (File, Open, Folder), CLion (open the folder), and Visual Studio Code with Microsoft's C/C++ and CMake Tools extensions.

In each of them, open the folder that holds `CMakeLists.txt`, not a single source file. oat's headers reach your sources through the build file, as [What `oat_use` set up](04-how-the-build-works.md) shows, so an editor that has not read the build file does not know what an `Array` is.

## In short

| | |
| --- | --- |
| Compiler | A version in [Where it runs](01-what-is-oat.md#where-it-runs), or newer |
| CMake | 3.29 or newer: `cmake --version` |
| Git | any version: `git --version` |
| Ninja | optional: `-G Ninja` |
| Ubuntu 24.04 | `sudo apt install g++-14`, `pipx install cmake`, and `-DCMAKE_CXX_COMPILER=g++-14` |
| Another compiler than the default | `-DCMAKE_CXX_COMPILER=...` on the first `cmake -S . -B build` |

---

Next: [Your first project](03-first-project.md)
