// A script of image and placement calls and frames under Kitty, Sixel (with
// and without a cell size) and half blocks. The harness tracks the live ids
// and the placements' rects so it only makes calls the contract allows.
//
// Checks one sink call per frame, that an unchanged frame sends only the
// wrapper, that every Kitty command and Sixel image in the output is well
// formed and shows the registered pixels, and that destroy frees everything.
#include "decode.h"

using namespace oat;
using namespace oat::tui;

namespace {

constexpr Str WRAPPER = "\x1b[?2026h\x1b[?2026l";

struct Capture {
  std::string bytes;
  u32 calls = 0;
  static void sink(void* ctx, Span<const u8> b) {
    Capture* c = static_cast<Capture*>(ctx);
    c->bytes.assign(reinterpret_cast<const char*>(b.data()), b.size());
    ++c->calls;
  }
};

struct Image {
  std::vector<u8> rgba;
  u16 w = 0, h = 0;
  bool live = false;
};

enum class PState : u8 { Free, Live, Removed };

struct Place {
  u32 image = 0;
  Rect rect;
  PState state = PState::Free;
};

struct World {
  Terminal t;
  Allocator a = heap();
  Capture cap;
  std::vector<Image> images;
  std::vector<Place> places;

  bool shown(const Place& p) const {
    return p.state == PState::Live && !p.rect.empty() && fuzz::right(p.rect) <= t.back.w &&
           fuzz::bottom(p.rect) <= t.back.h;
  }

  // The n-th id (1 upward) among those that pass `ok`, or 0 if none do.
  template <class Ok>
  static u32 choose(u32 count, u8 n, Ok ok) {
    u32 matches = 0;
    for (u32 i = 0; i < count; ++i) matches += ok(i);
    if (matches == 0) return 0;
    u32 k = n % matches;
    for (u32 i = 0; i < count; ++i)
      if (ok(i) && k-- == 0) return i + 1;
    return 0;
  }
  u32 live_image(u8 n) {
    return choose(static_cast<u32>(images.size()), n, [&](u32 i) { return images[i].live; });
  }
  u32 live_place(u8 n) {
    return choose(static_cast<u32>(places.size()), n, [&](u32 i) { return places[i].state == PState::Live; });
  }

  void check_output(Str s) {
    Graphics mode = t.caps.graphics;
    if (mode == Graphics::Sixel && (t.caps.cell_w == 0 || t.caps.cell_h == 0)) mode = Graphics::None;
    fuzz::KittyStream kitty;
    usize i = 0;
    while (i < s.size()) {
      if (s[i] != '\x1b') {
        ++i;
        continue;
      }
      FUZZ_CHECK(i + 1 < s.size());
      char intro = s[i + 1];
      if (intro == '[') {
        usize j = i + 2;
        while (j < s.size() && !(s[j] >= 0x40 && s[j] <= 0x7e)) ++j;
        FUZZ_CHECK(j < s.size());
        i = j + 1;
        continue;
      }
      FUZZ_CHECK(intro == '_' || intro == 'P');
      usize end = s.find("\x1b\\", i + 2);
      FUZZ_CHECK(end != Str::npos);
      Str body = s.substr(i + 2, end - i - 2);
      FUZZ_CHECK(body.find('\x1b') == Str::npos);
      if (intro == '_') {
        FUZZ_CHECK(mode == Graphics::Kitty);
        FUZZ_CHECK(kitty.command(body, [&](Str keys, const std::string& bytes) {
          Result<i64> id_value = parse_int(fuzz::kitty_value(keys, "i"));
          FUZZ_CHECK(id_value.has_value());
          u64 id = static_cast<u64>(*id_value);
          FUZZ_CHECK(id >= 1 && id <= images.size() && images[id - 1].live);
          const Image& img = images[id - 1];
          FUZZ_CHECK(bytes.size() == img.rgba.size());
          for (usize p = 0; p < bytes.size(); ++p) {
            u8 want = img.rgba[p];
            if (p % 4 == 3) want = want < 128 ? 0 : 255;
            FUZZ_CHECK(static_cast<u8>(bytes[p]) == want);
          }
        }));
      } else {
        FUZZ_CHECK(mode == Graphics::Sixel);
        fuzz::SixelImage d;
        FUZZ_CHECK(fuzz::sixel_decode(s.substr(i, end + 2 - i), d));
        bool found = false; // the size of a shown placement
        for (const Place& p : places)
          found = found || (shown(p) && d.w == p.rect.w * t.caps.cell_w && d.h == p.rect.h * t.caps.cell_h);
        FUZZ_CHECK(found);
      }
      i = end + 2;
    }
    FUZZ_CHECK(!kitty.uploading);
  }

  // Placements shown together must not overlap: the later one goes.
  void remove_overlaps() {
    for (u32 i = 0; i < places.size(); ++i) {
      if (!shown(places[i])) continue;
      for (u32 k = 0; k < i; ++k) {
        if (!shown(places[k]) || intersect(places[i].rect, places[k].rect).empty()) continue;
        t.remove_placement(i + 1);
        places[i].state = PState::Removed;
        break;
      }
    }
  }

  void frame(fuzz::Reader& r) {
    remove_overlaps();
    u16 x = fuzz::coord(r), y = fuzz::coord(r);
    Str text = r.str(r.byte() % 24);
    for (u32 pass = 0; pass < 2; ++pass) {
      t.begin_frame().put(x, y, text, Style{Color::indexed(1), Color{}, 0});
      u32 calls = cap.calls;
      t.end_frame(a);
      FUZZ_CHECK(cap.calls == calls + 1);
      Str out = cap.bytes;
      FUZZ_CHECK(out.starts_with(WRAPPER.substr(0, 8)) && out.ends_with(WRAPPER.substr(8)));
      if (pass == 1) FUZZ_CHECK(out == WRAPPER);
      check_output(out);
    }
    for (Place& p : places)
      if (p.state == PState::Removed) p.state = PState::Free;
  }
};

// Usually small; sometimes what a terminal might claim.
u16 cell_size(fuzz::Reader& r) {
  static constexpr u16 BIG[4] = {255, 1000, 4096, 0xffff};
  u8 b = r.byte();
  return b < 252 ? static_cast<u16>(1 + b % 12) : BIG[b - 252];
}

Rect rect(fuzz::Reader& r) {
  Rect out;
  out.x = fuzz::coord(r);
  out.y = fuzz::coord(r);
  out.w = static_cast<u16>(r.byte() < 240 ? r.byte() % 12 : fuzz::coord(r));
  out.h = static_cast<u16>(r.byte() < 240 ? r.byte() % 12 : fuzz::coord(r));
  return out;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const u8* data, usize size) {
  fuzz::Reader r{data, size};
  u64 before = heap_stats().live_bytes;
  {
    World wd;
    Caps caps;
    u8 mode = r.byte();
    switch (mode % 4) {
    case 0: caps.graphics = Graphics::Kitty; break;
    case 1:
      caps.graphics = Graphics::Sixel;
      caps.cell_w = cell_size(r);
      caps.cell_h = cell_size(r);
      // Both sides big is a caller asking for gigabytes; one still reaches the 65535 limit.
      if (caps.cell_w > 16) caps.cell_h = min<u16>(caps.cell_h, 16);
      break;
    case 2:
      caps.graphics = Graphics::Sixel;
      caps.cell_w = static_cast<u16>((mode & 4) ? r.byte() % 12 : 0);
      caps.cell_h = static_cast<u16>((mode & 4) ? 0 : r.byte() % 12);
      break;
    default: break;
    }
    caps.depth = (mode & 8) ? ColorDepth::TrueColor : ColorDepth::Indexed256;
    wd.t = Terminal::create(static_cast<u16>(r.byte() % 31), static_cast<u16>(r.byte() % 21), caps,
                            Capture::sink, &wd.cap, wd.a);

    for (u32 step = 0; step < 200 && !r.done(); ++step) {
      u8 op = r.byte();
      switch (op % 9) {
      case 0: {
        Image img;
        img.w = static_cast<u16>(1 + r.byte() % 9);
        img.h = static_cast<u16>(1 + r.byte() % 9);
        img.rgba.resize(static_cast<usize>(img.w) * img.h * 4);
        Span<const u8> src = r.take(1 + r.byte() % 16);
        for (usize i = 0; i < img.rgba.size(); ++i) img.rgba[i] = src.empty() ? 0 : src[i % src.size()];
        img.live = true;
        u32 id = wd.t.add_image(Pixels{img.rgba.data(), img.w, img.h}, wd.a);
        wd.images.push_back(std::move(img));
        FUZZ_CHECK(id == wd.images.size());
        break;
      }
      case 1: {
        u32 image = wd.live_image(r.byte());
        if (!image) break;
        Rect rc = rect(r);
        u32 id = wd.t.place(image, rc, wd.a);
        FUZZ_CHECK(id >= 1 && id <= wd.places.size() + 1);
        if (id == wd.places.size() + 1) wd.places.push_back({});
        FUZZ_CHECK(wd.places[id - 1].state == PState::Free);
        wd.places[id - 1] = Place{image, rc, PState::Live};
        break;
      }
      case 2: {
        u32 id = wd.live_place(r.byte());
        if (!id) break;
        Rect rc = rect(r);
        wd.t.move_placement(id, rc);
        wd.places[id - 1].rect = rc;
        break;
      }
      case 3: {
        u32 id = wd.live_place(r.byte());
        u32 image = wd.live_image(r.byte());
        if (!id || !image) break;
        wd.t.set_placement_image(id, image);
        wd.places[id - 1].image = image;
        break;
      }
      case 4: {
        u32 id = wd.live_place(r.byte());
        if (!id) break;
        wd.t.remove_placement(id);
        wd.places[id - 1].state = PState::Removed;
        break;
      }
      case 5: {
        u32 image = World::choose(static_cast<u32>(wd.images.size()), r.byte(), [&](u32 i) {
          if (!wd.images[i].live) return false;
          for (const Place& p : wd.places)
            if (p.state == PState::Live && p.image == i + 1) return false;
          return true;
        });
        if (!image) break;
        wd.t.remove_image(image, wd.a);
        wd.images[image - 1].live = false;
        break;
      }
      case 6: wd.t.resize(static_cast<u16>(r.byte() % 31), static_cast<u16>(r.byte() % 21), wd.a); break;
      case 7: wd.t.invalidate(); break;
      default: wd.frame(r); break;
      }
    }
    wd.frame(r);
    wd.t.destroy(wd.a);
  }
  FUZZ_CHECK(heap_stats().live_bytes == before);
  return 0;
}
