// src/tui/detect.cpp - terminal capability detection. See oat/tui/detect.h.

namespace oat::tui {

static constexpr u32 DETECT_KITTY_ID = 31;
static constexpr char DETECT_QUERY[] = "\x1b_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\x1b\\"
                                       "\x1b[16t"
                                       "\x1b[c";

static bool detect_starts_with(Str s, Str prefix) { return s.substr(0, prefix.size()) == prefix; }

static void detect_finish(Detect& d) {
  Caps& c = d.caps;
  if (c.cell_w == 0 || c.cell_h == 0) {
    c.cell_w = d.hint_cell_w;
    c.cell_h = d.hint_cell_h;
  }
  bool cell_known = c.cell_w > 0 && c.cell_h > 0;
  if (c.kitty) {
    c.graphics = Graphics::Kitty;
  } else if (c.sixel && cell_known) {
    c.graphics = Graphics::Sixel;
  } else {
    c.graphics = Graphics::None;
  }
  c.depth = d.truecolor_hint || c.kitty || c.sixel ? ColorDepth::TrueColor : ColorDepth::Indexed256;
  d.done = true;
}

Detect Detect::begin(const DetectHints& hints, u64 now_ns, Sink sink, void* sink_ctx) {
  Detect d;
  d.start_ns = now_ns;
  d.truecolor_hint = hints.colorterm == "truecolor" || hints.colorterm == "24bit";
  d.hint_cell_w = hints.cell_w;
  d.hint_cell_h = hints.cell_h;
  if (detect_starts_with(hints.term, "screen") || detect_starts_with(hints.term, "tmux")) {
    detect_finish(d);
    return d;
  }
  sink(sink_ctx, Span<const u8>(reinterpret_cast<const u8*>(DETECT_QUERY), sizeof(DETECT_QUERY) - 1));
  return d;
}

bool Detect::on_msg(const Msg& msg, u64 now_ns) {
  if (msg.kind != MsgKind::Reply) return false;
  if (done || poll(now_ns)) return true;
  const ReplyMsg& r = msg.reply;
  switch (r.kind) {
  case ReplyKind::Kitty:
    if (r.image_id == DETECT_KITTY_ID) caps.kitty = r.ok;
    break;
  case ReplyKind::CellSize:
    if (r.cell_w > 0 && r.cell_h > 0) {
      caps.cell_w = r.cell_w;
      caps.cell_h = r.cell_h;
    }
    break;
  case ReplyKind::DeviceAttributes:
    caps.sixel = r.sixel;
    detect_finish(*this);
    break;
  }
  return true;
}

bool Detect::poll(u64 now_ns) {
  if (!done && now_ns >= start_ns && now_ns - start_ns >= timeout_ns) detect_finish(*this);
  return done;
}

} // namespace oat::tui
