// oat/tui/image.h - images as terminal bytes: Kitty graphics, Sixel, half blocks.
//
// Every function here is pure. Encoders append to `out`, growing it through
// the Allocator, and emit only the image sequence itself: no cursor movement
// and nothing to switch modes. The renderer positions the cursor and frames
// the output. Scratch memory comes from the same Allocator and is freed
// before the call returns.
#pragma once

/// @header
/// Functions that turn RGBA pixels into the bytes a terminal draws an image from: Kitty graphics commands, Sixel images and half-block colours. `Pixels` is the view of an image that they all take.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/image.h>`, or `<oat/tui.h>` for all of oat::tui |
/// | Source | [`include/oat/tui/image.h`](../../../include/oat/tui/image.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Images and what the terminal can draw](../../guide/5-tui/08-images.md) |
///
/// Every function here reads its arguments and writes only to its outputs. The encoders append to an `Array<u8>`, growing it through the `Allocator`, and write only the image sequence itself, with no cursor movement and nothing that switches modes. The caller positions the cursor first, as [`Terminal`](terminal/Terminal.md) does. Scratch memory comes from the same `Allocator` and is freed before the call returns.
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Pixels`](image/Pixels.md) | A view of RGBA8 pixels that someone else owns. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`scale_nearest`](image/scale_nearest.md) | Scales an image without blending pixels. |
/// | [`kitty_upload`](image/kitty_upload.md) | Uploads pixels to the terminal as a Kitty image. |
/// | [`kitty_upload_png`](image/kitty_upload_png.md) | Uploads PNG bytes as a Kitty image. |
/// | [`kitty_place`](image/kitty_place.md) | Shows an uploaded image over a rectangle of cells. |
/// | [`kitty_remove_placement`](image/kitty_remove_placement.md) | Removes one placement of an image. |
/// | [`kitty_free`](image/kitty_free.md) | Removes an image and its placements. |
/// | [`kitty_delete_all`](image/kitty_delete_all.md) | Removes every image and placement. |
/// | [`sixel_encode`](image/sixel_encode.md) | Encodes an image as one Sixel image. |
/// | [`halfblock`](image/halfblock.md) | Reduces an image to two colours per cell. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/terminal.h`](terminal.md) | `Terminal::add_image` and `place`, which call these functions for you. |
/// | [`oat/tui/base.h`](base.md) | `Color` and `Caps`, which says which kind of image the terminal draws. |
/// | [`oat/tui/detect.h`](detect.md) | `Detect`, which finds out whether the terminal has Kitty or Sixel graphics. |
/// | [`Array`](../array/Array.md) | The array that the encoders append to. |
/// | [`Allocator`](../memory/Allocator.md) | Grows the array and provides scratch memory. |

#include "../array.h"
#include "../memory.h"
#include "base.h"

namespace oat::tui {

/// @page Pixels  tui::Pixels
/// ```cpp nocheck
/// struct Pixels {
///   const u8* rgba = nullptr;
///   u16 w = 0;
///   u16 h = 0;
///
///   constexpr bool empty() const { return w == 0 || h == 0; }
///   constexpr usize size_bytes() const { return static_cast<usize>(w) * h * 4; }
/// };
/// ```
///
/// A `Pixels` points to RGBA8 pixels that someone else owns. The pixels are stored row by row from top to bottom, 4 bytes per pixel in the order red, green, blue, alpha, with no padding between rows.
///
/// A pixel with alpha below 128 is transparent, and a pixel with any other alpha is fully opaque. No function in this header blends pixels.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `const u8* rgba` | The first byte of the first pixel. The default is `nullptr`. |
/// | `u16 w` | The width in pixels. The default is 0. |
/// | `u16 h` | The height in pixels. The default is 0. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`empty`](Pixels/empty.md) | Tests whether the width or the height is 0. |
/// | [`size_bytes`](Pixels/size_bytes.md) | Returns the number of bytes the pixels take. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`scale_nearest`](scale_nearest.md) | Scales an image without blending pixels. |
/// | [`kitty_upload`](kitty_upload.md) | Uploads pixels to the terminal as a Kitty image. |
/// | [`sixel_encode`](sixel_encode.md) | Encodes an image as one Sixel image. |
/// | [`halfblock`](halfblock.md) | Reduces an image to two colours per cell. |
///
/// ## Notes
///
/// A `Pixels` does not own its memory and frees nothing. The memory that `rgba` points to must stay valid while the `Pixels` is in use.
///
/// ## Example
///
/// ```cpp
/// // A 2 by 1 image: one red pixel and one transparent pixel.
/// const u8 px[] = {255, 0, 0, 255,  0, 0, 0, 0};
/// tui::Pixels img{px, 2, 1};
///
/// OAT_ASSERT(!img.empty());
/// OAT_ASSERT(img.size_bytes() == sizeof(px));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Terminal`](../terminal/Terminal.md) | Takes a `Pixels` in `add_image`. |
/// | [`tui::Color`](../base/Color.md) | The colour type that [`halfblock`](halfblock.md) writes. |
struct Pixels {
  const u8* rgba = nullptr;
  u16 w = 0;
  u16 h = 0;

  /// @page Pixels/empty  tui::Pixels::empty
  /// ```cpp nocheck
  /// constexpr bool empty() const { return w == 0 || h == 0; }
  /// ```
  ///
  /// Tests whether the image has no pixels. The encoders in this header append nothing for an empty image.
  ///
  /// ## Return value
  ///
  /// `true` if `w` or `h` is 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Pixels none;
  /// OAT_ASSERT(none.empty());
  ///
  /// const u8 px[] = {0, 0, 255, 255};
  /// tui::Pixels dot{px, 1, 1};
  /// OAT_ASSERT(!dot.empty());
  ///
  /// tui::Pixels flat{px, 1, 0};
  /// OAT_ASSERT(flat.empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`size_bytes`](size_bytes.md) | Returns 0 for an empty image. |
  /// | [`tui::Pixels`](../Pixels.md) | The type this function belongs to. |
  constexpr bool empty() const { return w == 0 || h == 0; }
  /// @page Pixels/size_bytes  tui::Pixels::size_bytes
  /// ```cpp nocheck
  /// constexpr usize size_bytes() const { return static_cast<usize>(w) * h * 4; }
  /// ```
  ///
  /// Returns the number of bytes the pixels take. The rows have no padding, so the count is the width times the height times 4.
  ///
  /// ## Return value
  ///
  /// `w * h * 4`, computed in `usize`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Pixels tile{nullptr, 16, 8};
  /// OAT_ASSERT(tile.size_bytes() == 512);
  ///
  /// u8 buf[4 * 4 * 4];
  /// tui::Pixels scaled = tui::scale_nearest(tile, 4, 4, Span<u8>(buf, sizeof(buf)));
  /// OAT_ASSERT(scaled.size_bytes() == sizeof(buf));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`empty`](empty.md) | Tests whether the size is 0. |
  /// | [`tui::scale_nearest`](../scale_nearest.md) | Needs an output of this many bytes. |
  constexpr usize size_bytes() const { return static_cast<usize>(w) * h * 4; }
};

/// @page scale_nearest  tui::scale_nearest
/// Scales `src` to `w` by `h` pixels and writes the result to `out`. Each destination pixel takes the source pixel under its centre, with no blending. Scaling by a whole multiple therefore repeats every pixel exactly, and pixel art stays sharp.
///
/// Use `scale_nearest` to size an image to whole cells before it is placed with the Kitty graphics protocol, which blurs an image that it has to scale itself.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `src` | The image to scale. If it is empty, every destination pixel is set to transparent black, all four bytes 0. |
/// | `w`, `h` | The size of the result in pixels. If either is 0, nothing is written. |
/// | `out` | The memory for the result, which belongs to the caller. It must hold at least `w * h * 4` bytes. |
///
/// ## Return value
///
/// A [`Pixels`](Pixels.md) of `w` by `h` whose `rgba` is the first byte of `out`.
///
/// ## Preconditions
///
/// Asserts that `out` holds at least `w * h * 4` bytes.
///
/// ## Complexity
///
/// Linear in `w * h`.
///
/// ## Notes
///
/// The result views `out` and becomes invalid when `out` is freed.
///
/// ## Example
///
/// ```cpp
/// // A 2 by 1 image: red, then blue.
/// const u8 px[] = {255, 0, 0, 255,  0, 0, 255, 255};
/// tui::Pixels img{px, 2, 1};
///
/// u8 buf[4 * 2 * 4];
/// tui::Pixels big = tui::scale_nearest(img, 4, 2, Span<u8>(buf, sizeof(buf)));
///
/// OAT_ASSERT(big.w == 4 && big.h == 2 && big.rgba == buf);
/// OAT_ASSERT(buf[1 * 4 + 0] == 255);   // pixel (1, 0) is red
/// OAT_ASSERT(buf[2 * 4 + 2] == 255);   // pixel (2, 0) is blue
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::kitty_upload`](kitty_upload.md) | Uploads the scaled image. |
/// | [`tui::halfblock`](halfblock.md) | Averages pixels when it shrinks an image. |
/// | [`tui::Pixels::size_bytes`](Pixels/size_bytes.md) | Returns the size that `out` needs. |
Pixels scale_nearest(Pixels src, u16 w, u16 h, Span<u8> out);

// ---------------------------------------------------------------------------
// Kitty graphics protocol
//
// Every command carries q=2, so the terminal never answers into the input
// stream. Image and placement ids must be non-zero.
//
// Kitty and Ghostty both scale a placement to its cells with linear
// filtering, so pixel art placed at a size other than its own blurs. Scale it
// with scale_nearest to the placement's pixel size (cols * cell_w by
// rows * cell_h, or a whole multiple of the source) before uploading.
// ---------------------------------------------------------------------------

/// @page kitty_upload  tui::kitty_upload
/// Appends to `out` the Kitty graphics commands that upload `img` to the terminal as image `id`. The terminal stores the image and shows nothing until [`kitty_place`](kitty_place.md) places it. Kitty and Ghostty understand these commands.
///
/// The pixels are sent as standard base64 in chunks of at most 4096 base64 bytes. The first command is `ESC _ G a=t,f=32,s=W,v=H,i=ID,q=2,m=1;<base64> ESC \`, each later chunk is `ESC _ G m=1;<base64> ESC \`, and the last chunk has `m=0`. An image that fits in one chunk is a single command with `m=0`. Alpha is sent as 0 below 128 and as 255 otherwise.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `img` | The image to upload. An empty image appends nothing. |
/// | `id` | The image id that later commands use to refer to the image. It must not be 0. |
/// | `out` | The array the commands are appended to. |
/// | `a` | The allocator that grows `out`. |
///
/// ## Preconditions
///
/// Asserts that `id` is not 0.
///
/// ## Notes
///
/// The command carries `q=2`, so the terminal does not answer into the input stream. The function writes no cursor movement.
///
/// Kitty and Ghostty scale a placement to its cells with linear filtering, so pixel art placed at a size other than its own blurs. Scale the image with [`scale_nearest`](scale_nearest.md) to the placement's size in pixels (`cols * cell_w` by `rows * cell_h`, or a whole multiple of the source) before uploading it.
///
/// ## Example
///
/// ```cpp
/// const u8 px[] = {255, 0, 0, 255};
/// tui::Pixels red{px, 1, 1};
///
/// Array<u8> out;
/// tui::kitty_upload(red, 7, out, h);
///
/// Str sent(reinterpret_cast<const char*>(out.data), out.len);
/// OAT_ASSERT(sent == "\x1b_Ga=t,f=32,s=1,v=1,i=7,q=2,m=0;/wAA/w==\x1b\\");
/// out.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::kitty_upload_png`](kitty_upload_png.md) | Uploads PNG bytes instead of pixels. |
/// | [`tui::kitty_place`](kitty_place.md) | Shows the uploaded image. |
/// | [`tui::kitty_free`](kitty_free.md) | Removes the image from the terminal. |
void kitty_upload(Pixels img, u32 id, Array<u8>& out, Allocator& a);

/// @page kitty_upload_png  tui::kitty_upload_png
/// Appends to `out` the Kitty graphics commands that upload the PNG file in `png` as image `id`. The commands are the same as those of [`kitty_upload`](kitty_upload.md), with `f=100` in place of `f=32,s=W,v=H`: the first is `ESC _ G a=t,f=100,i=ID,q=2,m=...;<base64> ESC \`.
///
/// The bytes are sent unchanged. The function does not parse them, so it does not check that they are a PNG file.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `png` | The bytes of a PNG file. An empty span appends nothing. |
/// | `id` | The image id that later commands use to refer to the image. It must not be 0. |
/// | `out` | The array the commands are appended to. |
/// | `a` | The allocator that grows `out`. |
///
/// ## Preconditions
///
/// Asserts that `id` is not 0.
///
/// ## Notes
///
/// Use this function for a PNG file that the program already has in memory. Like every Kitty command in this header, the commands carry `q=2`, so the terminal does not answer into the input stream.
///
/// ## Example
///
/// ```cpp
/// // The 8-byte PNG signature stands in for a whole file here.
/// const u8 png[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
///
/// Array<u8> out;
/// tui::kitty_upload_png(Span<const u8>(png, sizeof(png)), 3, out, h);
///
/// Str sent(reinterpret_cast<const char*>(out.data), out.len);
/// OAT_ASSERT(sent.starts_with("\x1b_Ga=t,f=100,i=3,q=2,m=0;"));
/// out.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::kitty_upload`](kitty_upload.md) | Uploads RGBA pixels instead of a PNG file. |
/// | [`tui::kitty_place`](kitty_place.md) | Shows the uploaded image. |
void kitty_upload_png(Span<const u8> png, u32 id, Array<u8>& out, Allocator& a);

/// @page kitty_place  tui::kitty_place
/// Appends to `out` the Kitty graphics command that shows image `id` as placement `placement` over `cols` by `rows` cells. The top left corner of the image is at the cursor, and the command leaves the cursor where it was (`C=1`). The command is `ESC _ G a=p,i=ID,p=P,c=COLS,r=ROWS,C=1,q=2 ESC \`.
///
/// Placing the same image and placement again moves the placement.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `id` | The image, uploaded earlier with [`kitty_upload`](kitty_upload.md) or [`kitty_upload_png`](kitty_upload_png.md). It must not be 0. |
/// | `placement` | The placement id. It must not be 0. |
/// | `cols`, `rows` | The size of the placement in cells. If either is 0, nothing is appended. |
/// | `out` | The array the command is appended to. |
/// | `a` | The allocator that grows `out`. |
///
/// ## Preconditions
///
/// Asserts that `id` and `placement` are both not 0.
///
/// ## Notes
///
/// The function writes no cursor movement. The caller moves the cursor to the top left cell first, as [`tui::Terminal`](../terminal/Terminal.md) does.
///
/// ## Example
///
/// ```cpp
/// Array<u8> out;
/// tui::kitty_place(7, 1, 4, 2, out, h);
///
/// Str sent(reinterpret_cast<const char*>(out.data), out.len);
/// OAT_ASSERT(sent == "\x1b_Ga=p,i=7,p=1,c=4,r=2,C=1,q=2\x1b\\");
///
/// out.len = 0;
/// tui::kitty_place(7, 1, 0, 2, out, h);
/// OAT_ASSERT(out.len == 0);
/// out.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::kitty_remove_placement`](kitty_remove_placement.md) | Removes the placement. |
/// | [`tui::kitty_upload`](kitty_upload.md) | Uploads the image that is placed. |
void kitty_place(u32 id, u32 placement, u16 cols, u16 rows, Array<u8>& out, Allocator& a);

/// @page kitty_remove_placement  tui::kitty_remove_placement
/// Appends to `out` the Kitty graphics command that removes placement `placement` of image `id`. The image stays uploaded, so it can be placed again without another upload. The command is `ESC _ G a=d,d=i,i=ID,p=P,q=2 ESC \`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `id` | The image. It must not be 0. |
/// | `placement` | The placement to remove. It must not be 0. |
/// | `out` | The array the command is appended to. |
/// | `a` | The allocator that grows `out`. |
///
/// ## Preconditions
///
/// Asserts that `id` and `placement` are both not 0.
///
/// ## Example
///
/// ```cpp
/// Array<u8> out;
/// tui::kitty_remove_placement(7, 2, out, h);
///
/// Str sent(reinterpret_cast<const char*>(out.data), out.len);
/// OAT_ASSERT(sent == "\x1b_Ga=d,d=i,i=7,p=2,q=2\x1b\\");
/// out.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::kitty_place`](kitty_place.md) | Makes the placement. |
/// | [`tui::kitty_free`](kitty_free.md) | Removes every placement and the image too. |
void kitty_remove_placement(u32 id, u32 placement, Array<u8>& out, Allocator& a);

/// @page kitty_free  tui::kitty_free
/// Appends to `out` the Kitty graphics command that removes every placement of image `id` and frees the image's pixels in the terminal. The command is `ESC _ G a=d,d=I,i=ID,q=2 ESC \`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `id` | The image to remove. It must not be 0. |
/// | `out` | The array the command is appended to. |
/// | `a` | The allocator that grows `out`. |
///
/// ## Preconditions
///
/// Asserts that `id` is not 0.
///
/// ## Example
///
/// ```cpp
/// Array<u8> out;
/// tui::kitty_free(7, out, h);
///
/// Str sent(reinterpret_cast<const char*>(out.data), out.len);
/// OAT_ASSERT(sent == "\x1b_Ga=d,d=I,i=7,q=2\x1b\\");
/// out.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::kitty_upload`](kitty_upload.md) | Uploads the image. |
/// | [`tui::kitty_remove_placement`](kitty_remove_placement.md) | Removes one placement and keeps the image. |
/// | [`tui::kitty_delete_all`](kitty_delete_all.md) | Removes every image. |
void kitty_free(u32 id, Array<u8>& out, Allocator& a);

/// @page kitty_delete_all  tui::kitty_delete_all
/// Appends to `out` the Kitty graphics command that removes every placement and every image from the terminal. The command is `ESC _ G a=d,d=A,q=2 ESC \`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `out` | The array the command is appended to. |
/// | `a` | The allocator that grows `out`. |
///
/// ## Example
///
/// ```cpp
/// Array<u8> out;
/// tui::kitty_delete_all(out, h);
///
/// Str sent(reinterpret_cast<const char*>(out.data), out.len);
/// OAT_ASSERT(sent == "\x1b_Ga=d,d=A,q=2\x1b\\");
/// out.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::kitty_free`](kitty_free.md) | Removes one image. |
void kitty_delete_all(Array<u8>& out, Allocator& a);

// ---------------------------------------------------------------------------
// Sixel
// ---------------------------------------------------------------------------

/// @page sixel_encode  tui::sixel_encode
/// Encodes `img` at its own size as one Sixel image and appends it to `out`. The image starts with `ESC P 0;1;0 q`, followed by the raster attributes `"1;1;W;H`, the colour registers and the pixels, and ends with `ESC \`. Transparent pixels leave the screen under them untouched.
///
/// The function writes only the image. The caller moves the cursor to the top left cell first, as [`tui::Terminal`](../terminal/Terminal.md) does.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `img` | The image to encode. An empty image appends nothing. |
/// | `out` | The array the bytes are appended to. |
/// | `a` | The allocator that grows `out` and provides the scratch memory. |
///
/// ## Notes
///
/// An image with at most 256 distinct opaque colours keeps every colour exactly, to Sixel's precision of 0 to 100 per channel. An image with more colours is mapped to the nearest colours of the xterm 6x6x6 colour cube, whose levels are 0, 95, 135, 175, 215 and 255, without dithering.
///
/// Colour registers are numbered in the order in which the colours first appear, reading the image row by row, and every register is defined in every image. The image is written in bands of six rows. Bands are separated by `-`, with none after the last, so the Sixel cursor stays on the image. A run of four or more equal sixels is written in the short form `!<count><sixel>`.
///
/// The scratch memory is 2 bytes per pixel plus 1 byte per column for each colour. The function takes it from `a` and frees it before it returns.
///
/// ## Example
///
/// ```cpp
/// const u8 px[] = {255, 0, 0, 255};
/// tui::Pixels red{px, 1, 1};
///
/// Array<u8> out;
/// tui::sixel_encode(red, out, h);
///
/// Str sent(reinterpret_cast<const char*>(out.data), out.len);
/// OAT_ASSERT(sent == "\x1bP0;1;0q\"1;1;1;1#0;2;100;0;0#0@\x1b\\");
/// out.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::kitty_upload`](kitty_upload.md) | Sends an image with the Kitty graphics protocol instead. |
/// | [`tui::halfblock`](halfblock.md) | Draws an image with text cells on a terminal that has no graphics. |
/// | [`tui::Caps`](../base/Caps.md) | Says which kind of image the terminal draws. |
void sixel_encode(Pixels img, Array<u8>& out, Allocator& a);

// ---------------------------------------------------------------------------
// Half blocks
// ---------------------------------------------------------------------------

/// @page halfblock  tui::halfblock
/// Reduces `img` to `cols` by `2 * rows` pixels, for drawing as the character U+2580 (upper half block) with the upper pixel as the foreground colour and the lower pixel as the background colour. The colours of cell (`x`, `y`) are written to `upper[y * cols + x]` and `lower[y * cols + x]`.
///
/// Each entry is a [`Color::rgb`](../base/Color.md), or `Color{}` where the pixel is transparent.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `img` | The image. If it is empty, every entry is `Color{}`. |
/// | `cols`, `rows` | The size of the result in cells. |
/// | `upper` | Receives the colour of the upper half of each cell. It must hold at least `cols * rows` entries. |
/// | `lower` | Receives the colour of the lower half of each cell. It must hold at least `cols * rows` entries. |
///
/// ## Preconditions
///
/// Asserts that `upper` and `lower` each hold at least `cols * rows` entries.
///
/// ## Notes
///
/// Along an axis that shrinks, a pixel of the result is the average of the opaque source pixels in its box, whose edges fall on whole pixels. The pixel is transparent when more than half of the box is transparent. Along an axis that grows or stays the same, a pixel takes the source pixel under its centre.
///
/// ## Example
///
/// ```cpp
/// // A 2 by 2 image: red, green on top; blue, transparent below.
/// const u8 px[] = {255, 0, 0, 255,  0, 255, 0, 255,
///                  0, 0, 255, 255,  0, 0, 0, 0};
/// tui::Pixels img{px, 2, 2};
///
/// tui::Color upper[2], lower[2];
/// tui::halfblock(img, 2, 1, Span<tui::Color>(upper, 2), Span<tui::Color>(lower, 2));
///
/// OAT_ASSERT(upper[0] == tui::Color::rgb(255, 0, 0));
/// OAT_ASSERT(lower[0] == tui::Color::rgb(0, 0, 255));
/// OAT_ASSERT(lower[1] == tui::Color{});
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Color`](../base/Color.md) | The type of each entry. |
/// | [`tui::scale_nearest`](scale_nearest.md) | Scales pixels without averaging them. |
/// | [`tui::sixel_encode`](sixel_encode.md) | Draws the image with real pixels on a terminal that has Sixel graphics. |
void halfblock(Pixels img, u16 cols, u16 rows, Span<Color> upper, Span<Color> lower);

} // namespace oat::tui
