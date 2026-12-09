# Images and what the terminal can draw

Show pixel images in the terminal, move and swap them, and write a program that still works where the terminal has no graphics at all.

Some terminals can draw real pixels, most cannot, and a program does not know which it has until it asks. `oat::tui` asks for you and, from the answer, draws an image with Kitty graphics, Sixel or half blocks. This chapter assumes you have read [Cells, colours and text](03-drawing.md).

<!-- prelude
using namespace oat::tui;
-->

## The stand needs a picture

Customers in the queue at your bubble tea stand cannot see a drink until Mina, who makes the drinks, hands it over, and many of them ask what the green flavour looks like. You want a picture of a cup on the screen in the colour of that flavour, one key to switch the flavour, and the arrow keys to move the picture to an empty part of the screen. The old laptop's terminal cannot draw pixels, so the picture has to work there as well. You try it in a program of its own before it goes next to the counter.

You will get there in three steps:

1. The picture, written as text and turned into pixels.
2. A model that moves the cup and picks its flavour.
3. A loop that waits for the terminal's answer and hands it the pictures.

## Three ways to draw a picture

| `Graphics::` | How the image is drawn | Needs |
| --- | --- | --- |
| `Kitty` | Real pixels, uploaded once and shown as an overlay. | A terminal with the Kitty graphics protocol, such as Kitty or Ghostty. |
| `Sixel` | Real pixels, sent again whenever the image moves or changes. | A terminal that reports Sixel, and a known cell size in pixels. |
| `None` | Half blocks: characters that split a cell into an upper and a lower half, each with its own colour. Two "pixels" per cell. | Nothing. Every terminal can do it. |

You write the same code for all three. The renderer picks by looking at `term.caps`, a `Caps` struct that says what this terminal can do: the graphics mode, whether colours are 24-bit or a palette of 256, and the size of a cell in pixels if it is known.

![On the left a small pixel image, four pixels wide and four high. On the right the same image as two rows of four terminal cells: each cell holds the upper-half-block character, with the upper pixel as its foreground colour and the lower pixel as its background colour.](../../images/guide/tui-halfblock.svg "Half blocks: one character, two colours, two pixels.")

Every screenshot in this guide is taken on a terminal without graphics, so the pictures in this chapter show the half-block version. On a terminal with Kitty graphics the same program draws the image at full resolution.

## Step 1: the picture as pixels

Before any terminal can show the cup, the program needs it as pixels. The cup is small enough to type in by hand.

<details><summary>The build file</summary>

The build file is the one from the first chapter. This program calls no C function, so it does not need the `<math.h>` line from the chapter on charts.

```cmake file=tea-stand/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(tea-stand LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # nothing here needs the OS layer, or SDL3
set(OAT_BUILD_TUI ON)   # build oat::tui, which is off by default
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(tea-stand src/main.cpp)
oat_use(tea-stand tui LINT src)
```

</details>

### The picture

This `src/main.cpp` replaces the one from the chapter before. The model, `update`, `view`, the loop and the `Resize` message carry over from earlier chapters; the picture and the calls that show it are new. The menu, the sales and the charts are left out, because this program only tries the picture.

`src/main.cpp` is the five blocks that follow, in order. The first block holds the picture, written as text with one character per pixel:

```cpp file=tea-stand/src/main.cpp
using namespace oat;
using namespace oat::tui;

inline constexpr u16 PX = 16;       // the picture is 16 x 16 pixels
inline constexpr u16 CUP_COLS = 16; // and is shown over 16 x 8 cells
inline constexpr u16 CUP_ROWS = 8;

// One character per pixel. '.' is transparent.
static constexpr const char* CUP[PX] = {
    "...........ss...", // s: the straw
    "..........ss....",
    ".........ss.....",
    "..llllllssllll..", // l: the lid
    ".llllllllllllll.",
    "..cttttttttttc..", // c: the cup, t: the tea
    "..cttttttttttc..",
    "..cttttttttttc..",
    "...cttttttttc...",
    "...cttttttttc...",
    "...ctptttptpc...", // p: pearls
    "...cptptptttc...",
    "....ctptptpc....",
    "....cpptpppc....",
    "....cccccccc....",
    "................",
};
```

`cup_pixels` turns the text into the bytes an image is made of: red, green, blue and alpha for each pixel:

```cpp file=tea-stand/src/main.cpp append
// The picture as RGBA bytes, with the tea in the colour given.
static void cup_pixels(Color tea, u8 out[PX * PX * 4]) {
  for (u32 i = 0; i < PX * PX; ++i) {
    Color c;
    switch (CUP[i / PX][i % PX]) {
    case 's': c = Color::rgb(240, 106, 203); break;
    case 'l': c = Color::rgb(255, 255, 255); break;
    case 'c': c = Color::rgb(169, 179, 189); break;
    case 'p': c = Color::rgb(60, 40, 30); break;
    case 't': c = tea; break;
    default: break;
    }
    u8* px = out + i * 4;
    px[0] = c.r;
    px[1] = c.g;
    px[2] = c.b;
    px[3] = c.kind == ColorKind::Rgb ? 255 : 0; // alpha: opaque or transparent
  }
}
```

## Step 2: a cup that moves

Where the cup stands and which flavour it shows are things the program knows, so they go in the model.

### The model and `update`

The model holds where the cup is, in cells, and which flavour it has. `update` moves it and keeps it inside the window:

```cpp file=tea-stand/src/main.cpp append
struct Model {
  u16 cols = 80;
  u16 rows = 24;
  u16 x = 4; // where the cup is, in cells
  u16 y = 3;
  u32 flavour = 0;
  bool quit = false;
};

void update(Model& m, const Msg& msg) {
  if (msg.kind == MsgKind::Resize) {
    m.cols = msg.resize.cols;
    m.rows = msg.resize.rows;
  }
  if (msg.kind == MsgKind::Key) {
    const KeyMsg& k = msg.key;
    if (k.key == Key::Left && m.x >= 2) m.x -= 2;
    if (k.key == Key::Right) m.x += 2;
    if (k.key == Key::Up && m.y >= 1) m.y -= 1;
    if (k.key == Key::Down) m.y += 1;
    if (k.key == Key::Char && k.codepoint == 'f') m.flavour = 1 - m.flavour;
    if (k.key == Key::Char && k.codepoint == 'q') m.quit = true;
  }
  // A placement that is not wholly on screen is not shown: keep it inside.
  if (m.cols >= CUP_COLS) m.x = min<u16>(m.x, m.cols - CUP_COLS);
  if (m.rows >= CUP_ROWS + 2) m.y = clamp<u16>(m.y, 1, m.rows - CUP_ROWS - 1);
}
```

### `view`

`view` draws a status line that says which way of drawing a picture this terminal uses (half blocks, Sixel or Kitty graphics), and a pattern of dots. It does not draw the cup:

```cpp file=tea-stand/src/main.cpp append
// caps: what the terminal can draw. A fact about it, not part of the model.
void view(const Model& m, const Caps& caps, Buffer& frame) {
  static constexpr const char* MODES[] = {"half blocks", "Sixel",
                                          "Kitty graphics"};
  char text[96];
  char size[24];
  Str cell = "unknown";
  if (caps.cell_w)
    cell = format_into(size, "%u x %u pixels", caps.cell_w, caps.cell_h);
  Str status = format_into(text, " images: %s   colour: %s   cell: %s",
                           MODES[static_cast<u32>(caps.graphics)],
                           caps.depth == ColorDepth::TrueColor ? "24-bit" : "256",
                           cell);
  // A pattern behind the picture: it shows through the transparent pixels.
  frame.fill(Rect{0, 1, frame.w, static_cast<u16>(frame.h - 2)}, "\xc2\xb7",
             Style{.fg = Color::indexed(240)});
  frame.put(0, 0, status, Style{.attrs = attr::Bold});
  frame.put(1, static_cast<u16>(frame.h - 1), "arrows move   f flavour   q quit",
            Style{.attrs = attr::Dim});
}
```

## Step 3: hand the picture to the terminal

The loop in `main` is the part that talks to the terminal, so it puts the cup on the screen once the terminal has said what it can draw.

### The terminal has to answer first

`open` sends the terminal three questions and returns without waiting. The answers arrive as messages a moment later, `Application` reads them, and then sets `app.ready` to `true` and fills in `app.term.caps`. A terminal that never answers is given up on after one second and gets text only.

Until `ready` is true the caps are the cautious default: no graphics, 256 colours. Text drawn in that time is fine. Anything that depends on the caps, above all the size of an image in pixels, has to wait.

### `main`

`main` waits for the terminal's answer, hands it the two pictures once, then on every trip tells it where the cup is and which picture to show. The sections after the screenshot explain each call:

```cpp file=tea-stand/src/main.cpp append
int main() {
  Allocator h = heap();
  Application app;
  if (!app.open({}, h)) return 1;

  Model model;
  model.cols = app.cols;
  model.rows = app.rows;
  u32 images[2] = {};
  u32 cup = 0; // the placement; 0 until the terminal has answered

  Msg msg;
  while (app.wait()) {
    while (app.next(msg)) update(model, msg);
    if (model.quit) app.quit();
    if (!app.ready) continue; // nothing is drawn until the terminal has answered

    Rect where{model.x, model.y, CUP_COLS, CUP_ROWS};
    if (cup == 0) {
      const Caps& caps = app.term.caps;
      // With a known cell size, scale to the exact pixels the cells cover.
      u16 w = caps.cell_w ? static_cast<u16>(CUP_COLS * caps.cell_w) : PX;
      u16 h_px = caps.cell_h ? static_cast<u16>(CUP_ROWS * caps.cell_h) : PX;
      Array<u8> scaled;
      scaled.resize(static_cast<u32>(w) * h_px * 4, h);
      static constexpr Color TEAS[2] = {Color::rgb(214, 170, 120),
                                        Color::rgb(75, 224, 138)};
      for (u32 i = 0; i < 2; ++i) {
        u8 art[PX * PX * 4];
        cup_pixels(TEAS[i], art);
        images[i] = app.term.add_image(
            scale_nearest(Pixels{art, PX, PX}, w, h_px, scaled.span()), h);
      }
      scaled.free(h);
      cup = app.term.place(images[0], where, h);
    }
    app.term.move_placement(cup, where);
    app.term.set_placement_image(cup, images[model.flavour]);

    view(model, app.term.caps, app.term.begin_frame());
    app.term.end_frame(h);
  }
  app.close();
  return 0;
}
```

![A terminal with a status line that reads "images: half blocks, colour: 24-bit, cell: unknown" above a field of dots. A blocky picture of a bubble tea cup with a pink straw moves to the right in steps, changes its tea from brown to green, and moves down. The dots show through the empty corners of the picture.](../../images/guide/tui-images.svg "`tea-stand`: arrows move the cup, `f` changes the flavour.")

### Images and placements

There are two kinds of id:

- An **image** is pixels you hand to the terminal once. `add_image(pixels, h)` copies them and returns an image id.
- A **placement** is an image shown over a rectangle of cells. `place(image, cells, h)` returns a placement id. One image can have many placements, which is how a map draws a hundred tiles from four pictures.

| Call | What it does |
| --- | --- |
| `term.add_image(Pixels{rgba, w, h}, a)` | Registers a copy of the pixels. Ids count up from 1 and are never reused. |
| `term.place(image, cells, a)` | Shows the image over `cells` from the next frame on. |
| `term.move_placement(id, cells)` | Moves or resizes a placement. |
| `term.set_placement_image(id, image)` | Shows another image in the same place. |
| `term.remove_placement(id)` | Stops showing it. |
| `term.remove_image(image, a)` | Frees the pixels. No placement may still use the image. |

None of these draw. They change what the terminal *should* show, and the next `end_frame` sends whatever is needed to get there. A frame in which no placement changed sends no image bytes at all, so calling `move_placement` with the same rectangle every frame, as the program does, costs nothing.

Placements are not part of `view`. `view` fills a buffer that is thrown away each frame; placements stay until you change them. The loop therefore keeps them in step with the model: after `update`, it tells the terminal where the model says the cup is.

`Pixels` is a pointer to RGBA bytes, four per pixel, row after row, and a width and height. Alpha is all or nothing: a value below 128 is transparent, and anything else is opaque.

### Sharp pixels

Pixel art should stay blocky when it is enlarged. With Kitty graphics the terminal scales an image smoothly to fit its cells, which blurs it. (With Sixel, oat scales it itself with hard edges.) The fix is to scale it yourself, with hard edges, to exactly the size in pixels that the placement covers:

```cpp
u8 art[16 * 16 * 4] = {};          // a 16 x 16 picture
Array<u8> big;
big.resize(160 * 160 * 4, h);      // room for 160 x 160
Pixels scaled = scale_nearest(Pixels{art, 16, 16}, 160, 160, big.span());
big.free(h);                       // after add_image has copied it
```

`scale_nearest` repeats pixels and blends nothing. The program computes the target size from the cell size: 16 columns of `cell_w` pixels by 8 rows of `cell_h`. That is why the loop waits for `ready`: before the answer, `cell_w` is 0.

### What a placement covers

With Kitty and Sixel, the cells under a placement are blanked, and whatever `view` draws there is not sent. Transparent pixels show the terminal's background. With half blocks the image is drawn into the frame as ordinary cells, on top of what `view` drew, and transparent pixels leave `view`'s cells alone. You can see that in the screenshot: the dots show through around the straw.

Three rules apply to placements:

- **Placements must not overlap.** Two that share a cell stop a debug build with `oat assert failed: placements overlap`.
- **An image must outlive its placements.** Remove the placements first; `remove_image` asserts otherwise.
- **A placement that is not wholly on screen is not shown.** It comes back once it fits again. This is what the last lines of `update` are for: they keep the cup inside the window after a move or a resize.

## Checking for graphics support

Half blocks give two pixels per cell: a 16 by 16 picture needs 16 columns and 8 rows. A tile that should fit in two cells gets two pixels by two, which is too few to show a picture. A program with small tiles checks first and draws something else:

```cpp
Caps caps;                            // from app.term.caps, once app.ready
bool crisp = caps.graphics != Graphics::None;
// crisp: place images. Otherwise: draw a coloured letter per tile with put().
```

You can also override the choice. `term.set_caps(caps)` with a `graphics` of your own switches the mode from the next frame on, for a user who knows their terminal better than the detection does. The dashboard example in [`examples/tui_dashboard`](../../../examples/tui_dashboard) cycles through the modes with a key, and draws its map both ways.

## What the stand has now

The screen shows a cup in the colour of the flavour a customer asks about, and the old laptop shows it too, in half blocks. One Saturday the count of cups on the screen at the end of the day is lower than the number of cups taken from the box, and you cannot tell which key press made it wrong. [The next chapter](09-beyond-the-console.md) runs the program with no terminal, so that a test can press the keys, and shows the screen at the far end of a connection.

## When not to use images

For anything that is text, a border or a chart, use cells: they work everywhere, in any font, and cost a few bytes. Use images for content that is a picture: a tile, a thumbnail, a logo. Under `screen` and `tmux` the questions are not asked at all, so plan for half blocks to be what many users see.

## In short

| You write | It means |
| --- | --- |
| `app.ready` | The terminal has answered; `app.term.caps` is final. |
| `term.caps.graphics` | `Kitty`, `Sixel` or `None`, which means half blocks. |
| `u32 img = term.add_image(Pixels{rgba, w, h}, a)` | Register pixels once. |
| `u32 p = term.place(img, Rect{x, y, cols, rows}, a)` | Show them over cells. |
| `move_placement`, `set_placement_image`, `remove_placement` | Change what is shown; `end_frame` sends the difference. |
| `scale_nearest(src, w, h, out)` | Enlarge pixel art without blur. |
| No overlap; inside the window; image outlives placements | The three rules. |

---

Next: [Other terminals: tests, sockets and sinks](09-beyond-the-console.md)
