// oat/tui/text.h - display width and grapheme clusters.
//
// Widths come from a table generated from the Unicode 18.0.0 database by
// tools/gen_width_table.py: East Asian Wide and Fullwidth and emoji with
// emoji presentation are 2; combining marks (Mn, Mc, Me), format characters
// (Cf: ZWJ, tags, ...), variation selectors and the Hangul jamo that join a
// syllable are 0; everything else, East Asian Ambiguous included, is 1.
//
// Clusters are a simplified UAX #29: a base code point plus the zero-width
// code points after it, emoji modifiers, ZWJ and the code point it joins, and
// a pair of regional indicators. A text-presentation emoji followed by U+FE0F
// is 2 wide. A C0 or C1 control is never drawn: it becomes a single space.
#pragma once

/// @header
/// These functions measure UTF-8 text in terminal columns, split it into grapheme clusters (the characters a reader sees) and wrap it into lines.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/text.h>`, or `<oat/tui.h>` for all of the terminal UI |
/// | Source | [`include/oat/tui/text.h`](../../../include/oat/tui/text.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Cells, colours and text](../../guide/5-tui/03-drawing.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Cluster`](text/Cluster.md) | One grapheme cluster and its width in columns. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`codepoint_width`](text/codepoint_width.md) | Returns the width of one code point. |
/// | [`next_cluster`](text/next_cluster.md) | Reads the next cluster of a string. |
/// | [`text_width`](text/text_width.md) | Returns the width of a string in columns. |
/// | [`wrap_next_line`](text/wrap_next_line.md) | Returns the next line of a string that fits in a width. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/buffer.h`](buffer.md) | `Buffer::set` and `Buffer::put`, which store clusters in cells. |
/// | [`oat/tui/widgets.h`](widgets.md) | `draw_paragraph` and `wrapped_height`, which wrap with `wrap_next_line`. |
/// | [`oat/base.h`](../base.md) | `Str`, the type of the text. |

#include "base.h"

namespace oat::tui {

/// @page Cluster  tui::Cluster
/// A `Cluster` is one grapheme cluster: the bytes that a terminal draws as one character, and the number of columns that the character takes. [`next_cluster`](next_cluster.md) reads clusters from text, and [`Buffer::set`](../buffer/Buffer/set.md) stores one in a cell.
///
/// `Cluster` has no default member values, so set both members when you make one by hand.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Str text` | The bytes of the cluster, which point into the input text, or `" "` for a control character. |
/// | `u8 width` | The number of columns: 0, 1 or 2. |
///
/// ## Notes
///
/// Widths come from a table that `tools/gen_width_table.py` generates from the Unicode 18.0.0 database. East Asian Wide and Fullwidth characters and emoji with emoji presentation are 2 columns wide. Combining marks (categories Mn, Mc and Me), format characters (category Cf, such as the zero width joiner and tags), variation selectors and the Hangul jamo that join a syllable are 0 columns wide. Every other character is 1 column wide, East Asian Ambiguous characters included.
///
/// Clusters follow a simplified form of Unicode Standard Annex #29. A cluster is a base code point followed by any zero-width code points, emoji modifiers, a zero width joiner together with the code point that it joins, and a second regional indicator after a first. A text-presentation emoji followed by U+FE0F is 2 columns wide. A C0 or C1 control character is never drawn: it becomes a single space.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Cluster wide{"\xe6\xbc\xa2", 2};   // made by hand: both members set
///
/// Buffer buf = Buffer::create(4, 1, h);
/// buf.set(0, 0, wide, {});
/// OAT_ASSERT(buf.at(0, 0).width == 2);
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`next_cluster`](next_cluster.md) | Reads the next cluster of a string. |
/// | [`tui::Cell`](../buffer/Cell.md) | Stores one cluster in a buffer. |
struct Cluster {
  Str text;  // bytes of the input, or " " for a control
  u8 width;  // 0, 1 or 2
};

/// @page codepoint_width  tui::codepoint_width
/// Returns the number of columns that the code point `cp` takes on its own, from the width table described under [`Cluster`](Cluster.md).
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `cp` | The Unicode code point. |
///
/// ## Return value
///
/// 0, 1 or 2. A C0 or C1 control character gives 1, since it is drawn as a space.
///
/// ## Notes
///
/// A text-presentation emoji gives 1 here, even though it is 2 columns wide when U+FE0F follows it. To measure a cluster or a string, use [`next_cluster`](next_cluster.md) or [`text_width`](text_width.md), which take such pairs into account.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// OAT_ASSERT(codepoint_width('A') == 1);
/// OAT_ASSERT(codepoint_width(0x6f22) == 2);   // a CJK ideograph
/// OAT_ASSERT(codepoint_width(0x0301) == 0);   // a combining acute accent
/// OAT_ASSERT(codepoint_width('\t') == 1);     // a control character
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`text_width`](text_width.md) | Returns the width of a whole string. |
/// | [`next_cluster`](next_cluster.md) | Returns the width of one cluster. |
u8 codepoint_width(u32 cp);

/// @page next_cluster  tui::next_cluster
/// Reads the grapheme cluster that starts at `text[*index]` and moves `*index` past it. Malformed UTF-8 decodes as U+FFFD. The rules for what makes a cluster are given under [`Cluster`](Cluster.md).
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `text` | The UTF-8 [`Str`](../../base/Str.md) to read. |
/// | `index` | The byte offset at which to start. It must be less than `text.size()`, and the function does not check this. On return it is the offset of the next cluster. |
///
/// ## Return value
///
/// The cluster. Its `text` is a view into `text`, except for a C0 or C1 control character, which gives `Cluster{" ", 1}`. A control character is always a cluster of its own.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Str word = "e\xcc\x81t\xc3\xa9";   // "e" and a combining accent, "t", "é"
/// u32 count = 0;
/// for (u32 i = 0; i < word.size();) {
///   Cluster c = next_cluster(word, &i);
///   OAT_ASSERT(c.width == 1);
///   count += 1;
/// }
/// OAT_ASSERT(count == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`text_width`](text_width.md) | Adds up the widths of every cluster. |
/// | [`Buffer::set`](../buffer/Buffer/set.md) | Stores a cluster in a cell. |
/// | [`tui::Cluster`](Cluster.md) | The type that this function returns. |
Cluster next_cluster(Str text, u32* index);

/// @page text_width  tui::text_width
/// Returns the number of columns that `text` takes on a terminal: the sum of the widths of its clusters, as [`next_cluster`](next_cluster.md) reads them.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `text` | The UTF-8 [`Str`](../../base/Str.md) to measure. |
///
/// ## Return value
///
/// The width in columns. A control character counts as 1, and so does a `'\n'`: the function does not split lines.
///
/// ## Complexity
///
/// Linear in the length of `text`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// OAT_ASSERT(text_width("hello") == 5);
/// OAT_ASSERT(text_width("na\xc3\xafve \xe6\xbc\xa2\xe5\xad\x97") == 10);   // "naïve 漢字"
/// OAT_ASSERT(text_width("e\xcc\x81") == 1);                               // a letter and a combining accent
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`codepoint_width`](codepoint_width.md) | Returns the width of one code point. |
/// | [`Buffer::put`](../buffer/Buffer/put.md) | Writes text and returns the column after it. |
u32 text_width(Str text);

/// @page wrap_next_line  tui::wrap_next_line
/// Returns the next line of `text`, starting at `*index`, that fits in `width` columns, and moves `*index` to the start of the line after it. The line breaks after a space, at a `'\n'`, or inside a word that is wider than the whole line.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `text` | The UTF-8 [`Str`](../../base/Str.md) to wrap. |
/// | `index` | The byte offset of the start of the line. It must be less than `text.size()`, and the function does not check this. On return it is the offset of the next line, past the spaces or the `'\n'` at which the line broke. |
/// | `width` | The number of columns that the line may take. |
///
/// ## Return value
///
/// The line, as a view into `text`, without the spaces at which it breaks and without the `'\n'`. Spaces at the start of the line are kept.
///
/// ## Notes
///
/// Where a line breaks at a run of several spaces, none of them is in the line: `"one  two"` wrapped at 4 columns gives `"one"` and then `"two"`.
///
/// Every call moves `*index` forward by at least one cluster, so a loop over the text always ends, even when `width` is 0. A word wider than `width` is split at a cluster boundary.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Str text = "one two three four five six";
/// u32 lines = 0;
/// for (u32 i = 0; i < text.size();) {
///   Str line = wrap_next_line(text, &i, 10);
///   print("[%s]\n", line);   // [one two], [three four], [five six]
///   lines += 1;
/// }
/// OAT_ASSERT(lines == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`text_width`](text_width.md) | Returns the width of a line. |
/// | [`Buffer::put`](../buffer/Buffer/put.md) | Writes each line into a buffer. |
/// | [`oat/tui/widgets.h`](../widgets.md) | `draw_paragraph` and `wrapped_height`, which wrap with this function. |
Str wrap_next_line(Str text, u32* index, u16 width);

} // namespace oat::tui
