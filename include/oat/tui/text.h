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

#include "base.h"

namespace oat::tui {

struct Cluster {
  Str text;  // bytes of the input, or " " for a control
  u8 width;  // 0, 1 or 2
};

// The width of one code point on its own: 0, 1 or 2. Controls are 1 (a space).
u8 codepoint_width(u32 cp);

// Reads the cluster starting at text[*index] and advances *index past it.
// Requires *index < text.size(). Malformed UTF-8 decodes as U+FFFD.
//
//   for (u32 i = 0; i < s.size();) { Cluster c = next_cluster(s, &i); ... }
Cluster next_cluster(Str text, u32* index);

// The sum of the widths of the clusters of `text`.
u32 text_width(Str text);

// Word wrap: returns the next line of `text` from *index that fits in `width`
// columns, without the spaces it breaks at, and advances *index to the start
// of the following line. Breaks after spaces, at '\n', or inside a word that
// is wider than the whole line. Always makes progress. Requires *index < text.size().
Str wrap_next_line(Str text, u32* index, u16 width);

} // namespace oat::tui
