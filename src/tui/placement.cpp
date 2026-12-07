// src/tui/placement.cpp - images placed on cell rectangles: Kitty, Sixel or half blocks.

namespace oat::tui {

// Sixel without a cell size falls back to half blocks.
static Graphics place_mode(const Caps& c) {
  if (c.graphics == Graphics::Sixel && (c.cell_w == 0 || c.cell_h == 0)) return Graphics::None;
  return c.graphics;
}

// The image the placement should show this frame, or 0.
static u32 place_wanted(const Placement& p, const Buffer& screen, const Caps& caps) {
  if (p.state != Placement::Live || p.rect.empty()) return 0;
  if (static_cast<u32>(p.rect.x) + p.rect.w > screen.w) return 0;
  if (static_cast<u32>(p.rect.y) + p.rect.h > screen.h) return 0;
  // A Sixel image is at most 65535 pixels either way.
  if (place_mode(caps) == Graphics::Sixel && (static_cast<u32>(p.rect.w) * caps.cell_w > 0xffff ||
                                              static_cast<u32>(p.rect.h) * caps.cell_h > 0xffff))
    return 0;
  return p.image;
}

static TermImage& place_image(Array<TermImage>& images, u32 id) {
  OAT_ASSERT(id >= 1 && id <= images.len && images[id - 1].rgba);
  return images[id - 1];
}

static Placement& place_live(Array<Placement>& placements, u32 id) {
  OAT_ASSERT(id >= 1 && id <= placements.len && placements[id - 1].state == Placement::Live);
  return placements[id - 1];
}

static Pixels place_pixels(const TermImage& img) { return Pixels{img.rgba, img.w, img.h}; }

// Draws `img` over r as U+2580 / U+2584 cells, leaving fully transparent cells alone.
static void place_halfblock(Buffer& back, TermImage& img, Rect r, Allocator& a) {
  u32 n = static_cast<u32>(r.w) * r.h;
  if (img.cells_cols != r.w || img.cells_rows != r.h) {
    img.cells.resize_uninitialized(2 * n, a);
    halfblock(place_pixels(img), r.w, r.h, Span<Color>(img.cells.data, n),
              Span<Color>(img.cells.data + n, n));
    img.cells_cols = r.w;
    img.cells_rows = r.h;
  }
  for (u16 y = 0; y < r.h; ++y) {
    for (u16 x = 0; x < r.w; ++x) {
      Color up = img.cells[static_cast<u32>(y) * r.w + x];
      Color lo = img.cells[n + static_cast<u32>(y) * r.w + x];
      u16 cx = static_cast<u16>(r.x + x), cy = static_cast<u16>(r.y + y);
      if (up.kind != ColorKind::Default)
        back.set(cx, cy, Cluster{Str("\xe2\x96\x80"), 1}, Style{up, lo, 0});
      else if (lo.kind != ColorKind::Default)
        back.set(cx, cy, Cluster{Str("\xe2\x96\x84"), 1}, Style{lo, Color{}, 0});
    }
  }
}

u32 Terminal::add_image(Pixels px, Allocator& a) {
  OAT_ASSERT(!px.empty() && px.rgba != nullptr);
  TermImage img;
  img.rgba = static_cast<u8*>(a.alloc(px.size_bytes(), 1));
  std::memcpy(img.rgba, px.rgba, px.size_bytes());
  img.w = px.w;
  img.h = px.h;
  images.push(img, a);
  return images.len;
}

void Terminal::remove_image(u32 image, Allocator& a) {
  TermImage& img = place_image(images, image);
  for (const Placement& p : placements)
    OAT_ASSERT(p.state != Placement::Live || p.image != image);
  if (img.uploaded) freed_images.push(image, a);
  a.free(img.rgba, place_pixels(img).size_bytes());
  img.cells.free(a);
  img = TermImage{};
}

u32 Terminal::place(u32 image, Rect cells, Allocator& a) {
  place_image(images, image);
  Placement p;
  p.image = image;
  p.rect = cells;
  p.state = Placement::Live;
  if (!free_placements.is_empty()) {
    u32 id = free_placements.pop();
    placements[id - 1] = p;
    return id;
  }
  placements.push(p, a);
  return placements.len;
}

void Terminal::move_placement(u32 placement, Rect cells) {
  place_live(placements, placement).rect = cells;
}

void Terminal::set_placement_image(u32 placement, u32 image) {
  place_image(images, image);
  place_live(placements, placement).image = image;
}

void Terminal::remove_placement(u32 placement) {
  Placement& p = place_live(placements, placement);
  p.state = Placement::Removed;
  p.image = 0;
}

void Terminal::prepare_placements(Allocator& a) {
  Graphics mode = place_mode(caps);
  if (full_redraw) {
    for (Placement& p : placements) p.shown_image = 0;
    for (TermImage& img : images) img.uploaded = false;
    freed_images.clear(); // emit_delete_all freed them
  }
  if (mode == Graphics::Kitty) {
    for (u32 i = 0; i < placements.len; ++i) {
      const Placement& p = placements[i];
      if (p.shown_image && p.shown_image != place_wanted(p, back, caps))
        kitty_remove_placement(p.shown_image, i + 1, out, a);
    }
    for (u32 id : freed_images) kitty_free(id, out, a);
    freed_images.clear();
  }

  for (Placement& p : placements) {
    u32 want = place_wanted(p, back, caps);
    bool same = want && want == p.shown_image && p.rect == p.shown_rect;
    // Text erases a Sixel, so its old cells are repainted.
    if (mode == Graphics::Sixel && p.shown_image && !same) mark(p.shown_rect, cell_flag::Force);
    if (!want) continue;
    for (u16 y = p.rect.y; y < p.rect.bottom(); ++y) {
      for (u16 x = p.rect.x; x < p.rect.right(); ++x) {
        u8& f = flags[static_cast<u32>(y) * back.w + x];
        OAT_ASSERT_MSG(!(f & cell_flag::Placed), "placements overlap");
        f |= cell_flag::Placed;
        if (mode != Graphics::None) back.set(x, y, Cluster{Str(" "), 1}, Style{});
      }
    }
    // The cells a shown image keeps covering already hold blanks. A Kitty
    // image is an overlay, so text never needs drawing under it again.
    if (mode == Graphics::None) place_halfblock(back, images[want - 1], p.rect, a);
    else if (mode == Graphics::Kitty && p.shown_image)
      mark(intersect(p.rect, p.shown_rect), cell_flag::Skip);
    else if (same) mark(p.rect, cell_flag::Skip);
  }
}

void Terminal::emit_placements(Allocator& a) {
  Graphics mode = place_mode(caps);
  for (u32 i = 0; i < placements.len; ++i) {
    Placement& p = placements[i];
    u32 want = mode == Graphics::None ? 0 : place_wanted(p, back, caps);
    Rect r = p.rect;
    if (want && (want != p.shown_image || r != p.shown_rect)) {
      TermImage& img = images[want - 1];
      emit_move(r.x, r.y, a);
      if (mode == Graphics::Kitty) {
        if (!img.uploaded) kitty_upload(place_pixels(img), want, out, a);
        img.uploaded = true;
        kitty_place(want, i + 1, r.w, r.h, out, a);
      } else {
        u32 pw = static_cast<u32>(r.w) * caps.cell_w;
        u32 ph = static_cast<u32>(r.h) * caps.cell_h;
        OAT_ASSERT(pw <= 0xffff && ph <= 0xffff);
        if (img.w == pw && img.h == ph) {
          sixel_encode(place_pixels(img), out, a);
        } else {
          usize n = static_cast<usize>(pw) * ph * 4;
          u8* scaled = static_cast<u8*>(a.alloc(n, 1));
          sixel_encode(scale_nearest(place_pixels(img), static_cast<u16>(pw), static_cast<u16>(ph),
                                     Span<u8>(scaled, n)),
                       out, a);
          a.free(scaled, n);
        }
        // Where a Sixel leaves the cursor differs between terminals.
        pen_known = false;
        emit_move(r.x, r.y, a);
      }
    }
    p.shown_image = want;
    p.shown_rect = want ? r : Rect{};
    if (p.state == Placement::Removed) {
      p.state = Placement::Free;
      free_placements.push(i + 1, a);
    }
  }
}

} // namespace oat::tui
