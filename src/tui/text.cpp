// src/tui/text.cpp - clusters, widths and word wrap.

namespace oat::tui {

static u8 width_lookup(u32 cp); // width_table.cpp

static bool text_is_control(u32 cp) { return cp < 0x20 || (cp >= 0x7f && cp < 0xa0); }
static bool text_is_regional(u32 cp) { return cp >= 0x1f1e6 && cp <= 0x1f1ff; }
static bool text_is_modifier(u32 cp) { return cp >= 0x1f3fb && cp <= 0x1f3ff; }

u8 codepoint_width(u32 cp) {
  if (text_is_control(cp)) return 1;
  u8 c = width_lookup(cp);
  return c == 3 ? 1 : c;
}

Cluster next_cluster(Str text, u32* index) {
  u32 start = *index;
  u8 b = static_cast<u8>(text[start]);
  // ASCII followed by ASCII cannot be extended: no table, no decode.
  if (b >= 0x20 && b < 0x7f &&
      (start + 1 == text.size() || static_cast<u8>(text[start + 1]) < 0x80)) {
    *index = start + 1;
    return Cluster{text.substr(start, 1), 1};
  }

  u32 base = utf8_decode(text, index);
  if (text_is_control(base)) return Cluster{Str(" "), 1};
  u8 cls = width_lookup(base);
  u8 width = cls == 3 ? 1 : cls;
  bool regional_open = text_is_regional(base);
  bool joined = false; // the previous code point was ZWJ

  while (*index < text.size()) {
    u32 at = *index;
    u32 cp = utf8_decode(text, &at);
    if (text_is_control(cp)) break;
    if (joined) {
      joined = false;
    } else if (width_lookup(cp) == 0) {
      if (cp == 0x200d) joined = true;
      if (cp == 0xfe0f && cls == 3) width = 2;
    } else if (text_is_modifier(cp)) {
    } else if (regional_open && text_is_regional(cp)) {
      regional_open = false;
    } else {
      break;
    }
    *index = at;
  }
  return Cluster{text.substr(start, *index - start), width};
}

u32 text_width(Str text) {
  u32 w = 0;
  for (u32 i = 0; i < text.size();) w += next_cluster(text, &i).width;
  return w;
}

Str wrap_next_line(Str text, u32* index, u16 width) {
  u32 start = *index;
  u32 used = 0;
  u32 break_at = U32_MAX; // end of the last word that fit
  u32 i = start;
  while (i < text.size()) {
    if (text[i] == '\n') {
      *index = i + 1;
      return text.substr(start, i - start);
    }
    u32 next = i;
    Cluster c = next_cluster(text, &next);
    bool space = text[i] == ' ';
    if (space && i > start && text[i - 1] != ' ') break_at = i;
    if (used + c.width > width) {
      u32 end = space ? i : break_at;
      while (space && end > start && text[end - 1] == ' ') --end; // every space of the run it breaks at
      if (end == U32_MAX) end = i > start ? i : next;
      u32 resume = end == next ? next : end;
      while (resume < text.size() && text[resume] == ' ') ++resume;
      if (resume < text.size() && text[resume] == '\n' && space) ++resume;
      *index = resume;
      return text.substr(start, end - start);
    }
    used += c.width;
    i = next;
  }
  *index = i;
  return text.substr(start, i - start);
}

} // namespace oat::tui
