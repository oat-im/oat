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
- Whole sentences, at a high-school reading level. Every sentence in a paragraph, list item or callout has a subject and a verb, and a verb has its object: "This chapter assumes you have read [Arrays](...)", not "This chapter assumes [Arrays](...)". Headings and table cells may be short.
- No sentence starts with "But", "And" or "Or". Join it to the sentence before, or start with the subject.
- Say the plain thing, not a figure of speech for it. A function has a type or takes arguments; it does not have a "shape". Data has a layout. A chart rises and falls.
- Second person, present tense, active verbs. "`push` copies the value in", not "the value will be copied".
- No selling: nothing is "powerful", "blazing", "simple" or "just". If something is fast, give a rounded comparison ("about a tenth of the time") and link `docs/benchmarks.md`, which holds the exact numbers.
- Nothing that goes stale: no exact timings, no counts of things that grow (libraries, containers, error codes), no versions of other software outside the requirements in [What oat is](1-start/01-what-is-oat.md) and [Install the tools](1-start/02-tools.md), and no "currently" or "new".
- No exclamation marks, no emoji, no rhetorical questions as headings. Headings are sentence case.
- Colons and full stops rather than dashes. British spelling where the repository uses it (colour, centre, behaviour), `-ize` endings.
- Never state what you have not checked in the headers or by running it. An error message in a chapter is one the compiler really printed.

## Parts of a chapter

1. `# Title`.
2. One sentence, under 150 characters, that says what the reader will be able to do. It is shown in every chapter list, so it must stand alone.
3. A short paragraph: what this is for, and what the reader should have read or done first ("This chapter assumes you have read ...").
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
| ` ```cpp file=<project>/src/main.cpp append part=update ` | The same, and the part gets a name. A later block with `part=update` and no `append` replaces that part where it stands and leaves the rest of the file alone. For changing one function of a program the guide built earlier. |
| ` ```console run=<project> ` | Lines starting `$ ` are run in the project's folder after it is built; the lines under each must be exactly what it prints. A line of `...` matches any number of lines. |
| ` ```console ` | Shown, not run: output that varies, such as a build log. |

Something a block needs but the reader should not see goes in a hidden prelude, which is compiled as a `decl` block:

```text
<!-- prelude
struct Enemy { u32 hp; };
-->
```

Name projects `<guide>-<what>` (`core-arrays`, `math-tones`) so they cannot collide. A guide may instead build one project through all its chapters, as the Terminal UI guide builds `tea-stand`: each chapter then opens with what the people in the story need next, adds it in numbered steps, and ends with `## What the stand has now`, which says what the program does and what is still missing. Every project's `CMakeLists.txt` gets oat the way [the first project](1-start/03-first-project.md) does, so it builds for a reader who copies it and for the checker alike. A project that needs SDL3 carries the word `sdl3` on its fences and is skipped where SDL3 is not installed.

Prefer a whole program with a `run=` block over a fragment whenever the output teaches something.

Samples print with `print` and format with `format_into` and `appendf`, never with `printf` or `snprintf`. A project that calls another C function gets its header with `target_precompile_headers(<name> PRIVATE <math.h>)`.

## The reference

The reference follows cppreference: everything that a header declares has its own page. A reference page states; it does not teach.

The pages are written in the headers, as `///` comments above what they document. [`tools/gen_reference.py`](../../tools/gen_reference.py) turns the comments into pages, the site build calls it, and no generated page is committed. A change to a declaration and the change to its page are therefore one edit in one file.

```cpp nocheck
/// @page Uuid/v7
/// Makes a version 7 id, as RFC 9562 defines it. The id starts with 48 bits of
/// time, so ids made later compare greater than ids made earlier.
///
/// ## Parameters
/// ...
static constexpr Uuid v7(u64 unix_ms, u64 rand_a, u64 rand_b);
```

| First line of the comment | The page |
| --- | --- |
| `/// @header` | The page for the header itself, `oat/uuid.h`. |
| `/// @page Uuid/v7` | A page at that path under the header's directory, with the title `Uuid::v7`. |
| `/// @page File/read  os::File::read` | The same, with its title. Give the title where it is not the path with `::` for `/`: a name in a namespace, several names on one page (`min, max`), an operator. |

A type, enumeration, function, macro, constant or alias is a page at `<Name>`. A member function is a page at `<Type>/<member>`, and all the constructors of a type are one page at `<Type>/<Type>`. Overloads of one name share a page. Where a type and a function have names that differ only in case (`Poller::Watch` and `Poller::watch`), the function's page ends in `_fn` (`Poller/watch_fn`). Data members and enumerators are rows on the page of their type, in a table headed `Member` or `Enumerator`. The site reads these paths and titles: it builds the reference's sidebar and index from them, and it links each name in a code block, on any page of the site, to the page or row that documents it.

The rest of the comment is the page in Markdown: what the declaration does, then Parameters, Return value, Errors, Preconditions, Notes, an Example that the checker compiles, and See also, each only where there is something to say. "Asserts that" means a check that only a debug build makes, and "Checks that" means one that every build makes. The declaration block at the top of the page is the declaration under the comment, as the header has it. A comment that starts with a ```` ```cpp nocheck ```` block of its own shows that block in its place, which is for overloads numbered on one page. A line that must end in a backslash ends in `\~` in the comment. The comments in [`include/oat/uuid.h`](../../include/oat/uuid.h) are the pattern.

Links in a comment are written as if the page were the file `docs/reference/<header>/<page path>.md`. Two pages are real files there, [`cmake.md`](../reference/cmake.md) and [`debuggers.md`](../reference/debuggers.md), and so is the text above the index.

## Figures

Every chapter has at least one figure, and it is there to explain, not to decorate: memory before and after, the path a value takes, what is on screen. Where the idea is a change over time (an array growing, an arena resetting, a message going round the loop), animate it.

Figures are drawn by code in `tools/guide_figures/figs_<guide>.py` with the helpers in `lib.py`, so that they share one look and follow light and dark mode. Regenerate with `python3 tools/gen_guide_figures.py`. Reference them with a description as the alt text and a caption as the title:

```text
![What the figure shows, for someone who cannot see it.](../../images/guide/name.svg "The caption under it.")
```

Screenshots of terminal programs are taken from the real program on a pseudo-terminal by the same tool (`--shots`), never drawn by hand. The checker keeps the program each chapter builds under `bin/<guide>/<chapter>/` in its work directory; give that work directory to the tool as a `--bin-dir`.

Look at every figure before committing it, in light and dark. Nothing may overlap, and no text may be smaller than 16 px at the figure's own width.

## Before you push

```bash
python3 tools/guide_check.py --compiler g++-14
python3 tools/gen_reference.py --out build/reference
python3 tools/guide_check.py --compiler g++-14 --root build/reference --work build/reference-check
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
