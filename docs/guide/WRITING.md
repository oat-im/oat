# Writing the guides

How a chapter is written, checked, illustrated and published. Read this before adding or changing one.

## Where things are

| Path | What it is |
| --- | --- |
| `docs/guide/<n>-<guide>/README.md` | A guide's front page: title, one-paragraph summary, who it is for. |
| `docs/guide/<n>-<guide>/<nn>-<chapter>.md` | A chapter. The number orders it; the title is its first heading. |
| `docs/images/guide/*.svg` | Figures and terminal screenshots, generated. |
| `tools/guide_check.py` | Compiles every code sample and runs every program in the guides. |
| `tools/gen_guide_figures.py`, `tools/guide_figures/` | Draws the figures and takes the screenshots. |
| `tools/site/` | Builds the site at library.oat.im from the markdown. |

Adding a chapter is adding a file: the site and the chapter lists pick it up. The lists between `<!-- chapters -->` markers are generated; run `python3 tools/site/build.py --sync-index` after adding, renaming or retitling a chapter.

## Who the reader is

Someone who has finished a first C++ course and has never seen oat. They know variables, functions, structs, pointers and references. They have not used CMake, templates beyond `vector<int>`, move semantics, allocators or a debugger's memory view. Say what a term means the first time it appears, in a clause, and carry on.

## Voice

The guides sound like the README: plain, exact and short.

- Say what a thing does, then when to use it, then what goes wrong. "An `Arena` hands out memory by moving a pointer forward" before any philosophy.
- Second person, present tense, active verbs. "`push` copies the value in", not "the value will be copied".
- No selling: nothing is "powerful", "blazing", "simple" or "just". If something is fast, give a rounded comparison ("about a tenth of the time") and link `docs/benchmarks.md`, which holds the exact numbers.
- Nothing that goes stale: no exact timings, no counts of things that grow (libraries, containers, error codes), no versions of other software outside the requirements in [What oat is](1-start/01-what-is-oat.md) and [Install the tools](1-start/02-tools.md), and no "currently" or "new".
- No exclamation marks, no emoji, no rhetorical questions as headings. Headings are sentence case.
- Colons and full stops rather than dashes. British spelling where the repository uses it (colour, centre, behaviour), `-ize` endings.
- Never state what you have not checked in the headers or by running it. An error message in a chapter is one the compiler really printed.

## Shape of a chapter

1. `# Title`.
2. One sentence, under 150 characters, that says what the reader will be able to do. It is shown in every chapter list, so it must stand alone.
3. A short paragraph: what this is for, and what the chapter assumes.
4. Sections under `##` headings, one idea each. Lead with the smallest working example; follow with the rule, the mistake and its error message, and when *not* to use the thing. Define a term before the code that uses it. Before a program longer than a screen, say which parts are new and what each does; show a guide's first program in parts.
5. `## In short`: a table of the five to eight calls or rules to remember.
6. A rule (`---`) and `Next: [Title](file.md)`. The site drops this line and draws its own navigation; GitHub readers need it.

A chapter is 900 to 1,800 words. If it is longer, it is two chapters.

Callouts are GitHub's (`> [!NOTE]`, `[!TIP]`, `[!IMPORTANT]`, `[!WARNING]`, `[!CAUTION]`), three at most per chapter. Instructions that differ by operating system go in `<details><summary>On Windows</summary>` blocks, with a blank line after the summary so the markdown inside is rendered.

Links between chapters are relative links to the `.md` file. A link to any other file in the repository (a header, an example) is also relative; the site turns it into a link to GitHub.

## Code is checked

`python3 tools/guide_check.py --compiler g++-14` must pass. Its docstring is the full reference; in brief, what follows the language on a fence's first line decides what happens to the block:

| Fence | Meaning |
| --- | --- |
| ` ```cpp ` | Statements. Compiled inside a function that already has `Allocator& h`, `Allocator& temp`, `Arena& frame` and `StrTable& names`, after `using namespace oat;`. |
| ` ```cpp cont ` | Continues the previous block's function, so it sees its variables. |
| ` ```cpp decl ` | Declarations at namespace scope: structs and functions. Later blocks see them. |
| ` ```cpp fails="text" ` | Must fail to compile, and the compiler's output must contain the text. Quote oat's own message, not the compiler's wording. The site labels the block *does not compile*. |
| ` ```cpp nocheck ` | Not compiled. For pseudo-code only; say why in the prose. |
| ` ```cpp file=<project>/src/main.cpp ` | A whole file of a project. A later block with the same path replaces it, so a chapter can grow a program step by step. Works for any language (`cmake file=<project>/CMakeLists.txt`). |
| ` ```cpp file=<project>/src/main.cpp append ` | Added to the end of the file, after a blank line. For showing a first program in parts, each followed by what it does. |
| ` ```console run=<project> ` | Lines starting `$ ` are run in the project's folder after it is built; the lines under each must be exactly what it prints. A line of `...` matches any number of lines. |
| ` ```console ` | Shown, not run: output that varies, such as a build log. |

Something a block needs but the reader should not see goes in a hidden prelude, which is compiled as a `decl` block:

```text
<!-- prelude
struct Enemy { u32 hp; };
-->
```

Name projects `<guide>-<what>` (`core-inventory`, `tui-counter`) so they cannot collide. Every project's `CMakeLists.txt` gets oat the way [the first project](1-start/03-first-project.md) does, so it builds for a reader who copies it and for the checker alike. A project that needs SDL3 carries the word `sdl3` on its fences and is skipped where SDL3 is not installed.

Prefer a whole program with a `run=` block over a fragment whenever the output teaches something.

Samples print with `print` and format with `format_into` and `appendf`, never with `printf` or `snprintf`. A project that calls another C function gets its header with `target_precompile_headers(<name> PRIVATE <math.h>)`.

## Figures

Every chapter has at least one figure, and it is there to explain, not to decorate: memory before and after, the path a value takes, what is on screen. Where the idea is a change over time (an array growing, an arena resetting, a message going round the loop), animate it.

Figures are drawn by code in `tools/guide_figures/figs_<guide>.py` with the helpers in `lib.py`, so that they share one look and follow light and dark mode. Regenerate with `python3 tools/gen_guide_figures.py`. Reference them with a description as the alt text and a caption as the title:

```text
![What the figure shows, for someone who cannot see it.](../../images/guide/name.svg "The caption under it.")
```

Screenshots of terminal programs are taken from the real program on a pseudo-terminal by the same tool (`--shots`), never drawn by hand.

Look at every figure before committing it, in light and dark. Nothing may overlap, and no text may be smaller than 16 px at the figure's own width.

## Before you push

```bash
python3 tools/guide_check.py --compiler g++-14
python3 tools/gen_guide_figures.py
python3 tools/site/build.py --sync-index
```

The `docs` workflow runs the first and the last on every pull request that touches the guides, and publishes the site when the change reaches `main`.

## Versions

The site keeps the guides of every release. What is on `main` is published at `library.oat.im/latest/`, and each release has a folder of its own, such as `library.oat.im/v0.2.4/`, that is built once and never changes. The menu beside the logo switches between them.

You do nothing to make a version. Tagging a release `vX.Y.Z` starts the `docs` workflow, which builds that release's folder from the tag and keeps it in the `gh-pages` branch. So write for `main`: a chapter describes the library as it is in the same commit, and the tag freezes both together. A fix to a chapter reaches `latest/` and the releases after it, not the ones before.

To see the whole tree as it is published, release folders and all:

```bash
python3 tools/site/archive.py --archive build/archive --out build/pages
python3 -m http.server -d build/pages
```

To build a release's folder again, run the `docs` workflow by hand from the Actions tab and give it the release's name. `tools/site/archive.py` says how each folder is made.
