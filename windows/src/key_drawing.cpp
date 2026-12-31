#include "key_drawing.h"

#include <memory>

namespace vkey {

using namespace Gdiplus;

namespace {
Color opaque(uint32_t rgb) { return Color(0xFF000000u | rgb); }
}  // namespace

std::optional<vk_key_sign> key_of(const IconStyle &style, int size) {
  const char *letter = style.kind == "text" ? style.value.c_str() : "";
  vk_key_sign sign{};
  if (!vk_key_sign_of(style.background.c_str(), static_cast<float>(size), letter, &sign)) {
    return std::nullopt;
  }
  return sign;
}

// The key without what is on it. It is put together on a canvas of its own and then poured into the
// outline, because GDI+ clips with hard edges.
void draw_key(Graphics &graphics, const vk_key_sign &key, int size) {
  PointF tile[49];
  for (int i = 0; i < 49; ++i) tile[i] = PointF(key.tile[i * 2], key.tile[i * 2 + 1]);
  GraphicsPath outline;
  outline.AddBeziers(tile, 49);
  outline.CloseFigure();
  const REAL side = static_cast<REAL>(size);
  Bitmap layer(size, size, PixelFormat32bppARGB);
  {
    Graphics on(&layer);
    on.SetSmoothingMode(SmoothingModeAntiAlias);
    on.SetPixelOffsetMode(PixelOffsetModeHalf);
    on.Clear(opaque(key.side));
    // The face is the same tile, moved up.
    std::unique_ptr<GraphicsPath> face(outline.Clone());
    Matrix up;
    up.Translate(0, -key.lip);
    face->Transform(&up);
    LinearGradientBrush shade(PointF(0, -key.lip), PointF(0, side - key.lip), opaque(key.face_top),
                              opaque(key.face_bottom));
    shade.SetWrapMode(WrapModeTileFlipXY);
    on.FillPath(&shade, face.get());
    const Pen edge(Color(0x80000000u | key.edge), side * 50 / 824);
    on.DrawPath(&edge, &outline);
  }
  const TextureBrush poured(&layer);
  graphics.FillPath(&poured, &outline);
}

}  // namespace vkey
