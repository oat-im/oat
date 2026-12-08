# Model, update and view

Keep the program's state in one struct, change it only in `update`, and draw every frame from it in `view`.

The counter in the first chapter had three parts and a loop. This chapter says why a program is divided that way, what belongs in each part, and what each part must not do. The arrangement is called the Elm architecture, after the language it was first written down for; [Bubble Tea](https://github.com/charmbracelet/bubbletea) uses it for terminal programs in Go, and `oat::tui` takes its names from there. The chapter assumes you have read [Your first terminal app](01-first-app.md).

## The pearls ran out

You run a bubble tea stand at a weekend market. You take the orders and Mina makes the drinks. On the first Saturday, the `tea-stand` program counted cups that Mina could not make, because nothing on the screen said that the pearls were gone. You want the laptop to know how many more cups the stand can make, to refuse a sale when the answer is none, and to go back to full when Mina has cooked a new pot. You also want the takings on the screen.

You would rather not try this out with a queue in front of you, so the program should also run at your kitchen table, with no terminal to take over, and print what the screen would show.

You will get there in three steps:

1. A model that remembers the pearls, and an `update` that sells a cup only while there are some.
2. A `view` that shows the takings and says when the stand has sold out.
3. A `main` that runs `update` and `view` with no terminal, so that you can try them at home.

## Data goes one way

| Step | What moves |
| --- | --- |
| Something happens | The loop gets a message. |
| `update(model, msg)` | The message changes the model. |
| `view(model, frame)` | The model is drawn into a frame. |
| `end_frame` | The frame goes to the terminal. |

Nothing goes the other way. `view` cannot change the model, and nothing reads the frame back. What is on screen therefore depends on the model and on nothing else: the same model always gives the same frame.

## What it replaces

Most UI toolkits are built from widget objects that remember things. A label remembers its text, a checkbox remembers whether it is ticked, and a list remembers which row is selected. The program has its own data as well, and its event handlers copy between the two: when a sale is made, add one to the count, then set the label's text.

Every handler that changes the data has to update every widget that shows it. Miss one, and the screen shows an old value until something else happens to refresh it.

![Two arrangements side by side. On the left the program's data says cups: 4 and a label on screen still says 3, because the handler that changed one did not change the other. On the right there is one model, cups: 4, and the frame is drawn from it by view, so it says 4.](../../images/guide/tui-one-way.svg "State kept in two places can disagree. A frame drawn from the model cannot.")

Here there is one copy of the state, the model, and no widget remembers anything. `view` draws the whole window from the model on every trip round the loop, so there is nothing to keep in step.

The price is that `view` runs again for every frame. In a terminal that is cheap: a window is a few thousand cells, and the library sends the terminal only the cells that changed.

## Step 1: remember the pearls

The counter gets a second fact: the stand has pearls for a few cups and must restock when they run out.

<details><summary>The build file</summary>

`CMakeLists.txt` is unchanged since the first chapter.

```cmake file=tea-stand/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(tea-stand LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # nothing here needs the OS layer, or SDL3
set(OAT_BUILD_TUI ON)   # build oat::tui, which is off by default
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(tea-stand src/main.cpp)
oat_use(tea-stand tui LINT src)
```

</details>

`src/main.cpp` is the file from the first chapter. Each of the four blocks in this chapter replaces the part of the same name there: the model, then `update`, `view` and `main`. This version leaves out the arrow keys, `-`, Esc and pouring, so that the new rules are easy to see.

### The model: facts

```cpp file=tea-stand/src/main.cpp part=model
using namespace oat;
using namespace oat::tui;

inline constexpr i32 STOCK = 3;         // cups the stand can make before it restocks
inline constexpr i32 PRICE_CENTS = 450; // what a cup costs

struct Model {
  i32 cups = 0;      // sold today
  i32 stock = STOCK; // cups it can still make
  bool quit = false;
};
```

The model holds what cannot be worked out from anything else. The takings are not in it: they are `cups` times the price, so `view` works them out. A value stored twice can disagree with itself, which is the problem the model was meant to remove.

`STOCK` is small so that the pot empties after a few presses.

### `update`: how the facts change

`+` sells a cup, and `r` says that Mina has cooked a new pot:

```cpp file=tea-stand/src/main.cpp part=update
void update(Model& m, const Msg& msg) {
  if (msg.kind != MsgKind::Key || msg.key.key != Key::Char) return;
  u32 c = msg.key.codepoint;
  if (c == 'q') m.quit = true;
  if (c == 'r') m.stock = STOCK;
  if (c == '+' && m.stock > 0) {
    ++m.cups;
    --m.stock;
  }
}
```

Every rule about the data is here. "A cup cannot be sold without pearls" is the `m.stock > 0` in one `if`, and no other part of the program has to know it.

`update` does not show "sold out", and it does not end the program when `q` is pressed. It records what happened and returns.

## Step 2: show the takings

Mina should see "Sold out" before she reaches for an empty pot, and you want the day's money on the screen. Both are lines in the new `view`.

### `view`: how the facts look

```cpp file=tea-stand/src/main.cpp part=view
void view(const Model& m, Buffer& frame) {
  i32 cents = m.cups * PRICE_CENTS; // worked out here, not stored in the model
  char text[48];
  frame.put(2, 1,
            format_into(text, "Cups sold: %d   Takings: %d.%02d", m.cups, cents / 100,
                        cents % 100),
            Style{.attrs = attr::Bold});

  Str stock = m.stock > 0 ? format_into(text, "Pearls for %d more", m.stock)
                          : Str("Sold out: press r to restock");
  frame.put(2, 3, stock, Style{});
  frame.put(2, 5, "+ sell   r restock   q quit", Style{.attrs = attr::Dim});
}
```

`view` decides what a model looks like. "Sold out" is not a fact of its own: it is how a stock of 0 is shown, so it is an expression in `view` and not a flag in the model.

`view` takes a `const Model&`, so the compiler refuses a `view` that changes the model:

```cpp decl fails
struct Stand { i32 cups = 0; };
void bad_view(const Stand& m, oat::tui::Buffer&) { ++m.cups; }
```

## Step 3: try it at the kitchen table

At home you want to see what the screen would show after a few sales. The new `main` needs no terminal.

### A `main` with no terminal

`update` and `view` are functions of their arguments, so they run without a terminal. This `main` makes up the messages, draws into a buffer of its own and prints the cells:

```cpp file=tea-stand/src/main.cpp part=main
// Draws the model into a buffer of 40 by 6 cells and prints the cells.
static void show(const Model& m, Allocator& a) {
  Buffer frame = Buffer::create(40, 6, a);
  view(m, frame);
  for (u16 y = 0; y < frame.h; ++y) {
    for (u16 x = 0; x < frame.w; ++x) {
      Str cell = frame.at(x, y).str();
      print("%s", cell);
    }
    print("\n");
  }
  frame.destroy(a);
}

int main() {
  Allocator h = heap();
  Model model;
  show(model, h);

  for (u32 i = 0; i < 4; ++i) update(model, Msg::make_char('+'));
  show(model, h);

  update(model, Msg::make_char('r'));
  show(model, h);
  return 0;
}
```

| Call | What it does |
| --- | --- |
| `Msg::make_char('+')` | Makes the message a `+` key would send. |
| `Buffer::create(40, 6, a)` | A blank grid of cells, here 40 columns by 6 rows. `begin_frame` hands out one like it. |
| `frame.at(x, y).str()` | The text in one cell. |
| `frame.destroy(a)` | Frees the buffer. |

```console run=tea-stand
$ ./build/tea-stand

  Cups sold: 0   Takings: 0.00

  Pearls for 3 more

  + sell   r restock   q quit

  Cups sold: 3   Takings: 13.50

  Sold out: press r to restock

  + sell   r restock   q quit

  Cups sold: 3   Takings: 13.50

  Pearls for 3 more

  + sell   r restock   q quit
```

Four `+` keys sold three cups: the fourth found no stock and `update` ignored it. The second frame says "Sold out" without anyone having told `view` that anything changed.

To run it full screen at the stand, replace `show` and `main` with the `main` from [the first chapter](01-first-app.md). The model, `update` and `view` stay as they are.

## What goes in the model

| In the model | Not in the model |
| --- | --- |
| Facts about the program's subject: cups sold, stock, the lines of a log. | Anything that can be computed from those: totals, percentages, "sold out". Compute it in `view`. |
| The state of the interface: which row is selected, how far a list has scrolled, which tab is open, the text being typed. | Where things are on screen. That is computed from the window size, in [Layout](04-layout.md). |
| The window size, once layout needs it. | Text formatted for display. Format it in `view`, into a local array. |

The state of the interface is easy to leave out of the model. The library's widgets remember nothing between frames, so if a selection or a scroll position should still be there on the next frame, it is a field of the model.

## What each part may do

| Part | May | Must not |
| --- | --- | --- |
| `update` | Read the message. Change the model. | Draw, print, read the clock, read or write files, call anything on `Application`. |
| `view` | Read the model. Draw into the frame. | Change the model. Keep a `static` variable that changes between frames. Read the clock or a file. |
| The loop in `main` | Everything else: open and close the terminal, end the program, do input and output. | Change the model, other than by calling `update`. |

Two things follow from these rules:

- **Ending the program is the loop's job.** `update` sets `quit` in the model and the loop calls `app.quit()` when it sees it. [Keys, mouse and messages](06-input.md) shows how `update` asks for other effects, such as saving a file.
- **Time arrives as a message.** `update` does not ask what time it is. A `Tick` message carries the time, so a test can pass any time it likes.

## Getting it wrong

- **A `static` in `view`.** A counter or a "last value" kept inside `view` is state outside the model. It works until the program draws two frames for one message, or a test calls `view` twice. Move it to the model and change it in `update`.
- **Slow work in `view`.** `view` runs for every frame. Sorting a long list or parsing text there repeats the work each time. Do it in `update`, when the data changes, and keep the result in the model.
- **A derived value in the model.** A `takings` field would have to be set everywhere `cups` is. It can be forgotten in one place.

## What the stand has now

The program sells a cup only while there are pearls, says when the stand has sold out, shows the takings, and runs at home without a terminal. On the next Saturday, Mina works at the far end of the stand and cannot read the plain text from there. [The next chapter](03-drawing.md) gives the screen a title bar and colours.

## When not to use it

A program that prints its result and exits has no frames and no messages, and needs none of this. Neither does a program whose screen never changes after it is drawn.

## In short

| You write | It means |
| --- | --- |
| `struct Model` | The one copy of the program's state, interface state included. |
| `void update(Model& m, const Msg& msg)` | The only place the model changes. No drawing, no input or output. |
| `void view(const Model& m, Buffer& frame)` | The whole frame from the model. Changes nothing. |
| A value computed in `view` | Something derived from the model, such as a total. |
| `m.quit = true;` then `app.quit()` in the loop | `update` records the wish; the loop acts on it. |
| `Msg::make_char('+')`, `Buffer::create(w, h, a)` | A made-up message and a buffer of your own: `update` and `view` without a terminal. |

---

Next: [Cells, colours and text](03-drawing.md)
