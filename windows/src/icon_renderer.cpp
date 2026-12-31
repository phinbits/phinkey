#include "icon_renderer.h"

#include "strings.h"
#include "vkey.h"

#include <objidl.h>

#include <algorithm>
namespace Gdiplus {
using std::max;
using std::min;
}  // namespace Gdiplus
#include <gdiplus.h>

#include <charconv>
#include <cmath>
#include <memory>
#include <optional>

namespace vkey {
namespace {

using namespace Gdiplus;

Color opaque(uint32_t rgb) { return Color(0xFF000000u | rgb); }

std::optional<vk_key_sign> key_of(const IconRequest &request) {
  const IconStyle &style = request.style;
  const char *letter = style.kind == "text" ? style.value.c_str() : "";
  vk_key_sign sign{};
  const float size = static_cast<float>(request.size);
  if (!vk_key_sign_of(style.background.c_str(), size, letter, &sign)) return std::nullopt;
  return sign;
}

bool is_light(uint32_t rgb) {
  const uint32_t red = rgb >> 16, green = (rgb >> 8) & 0xFF, blue = rgb & 0xFF;
  return red * 299 + green * 587 + blue * 114 > 150 * 1000;
}

// Automatic text must be readable on what is behind it: the box if there is one, else the taskbar.
Color text_color(const IconRequest &request) {
  if (const auto chosen = parse_color(request.style.foreground)) return opaque(*chosen);
  if (const auto key = key_of(request)) return opaque(key->ink);
  const auto box = parse_color(request.style.background);
  const bool on_light = box ? is_light(*box) : request.light_taskbar;
  return opaque(on_light ? 0x1A1A1A : 0xFFFFFF);
}

void add_rounded_box(GraphicsPath &path, const RectF &box) {
  const REAL corner = box.Width * 0.4f;
  path.AddArc(box.X, box.Y, corner, corner, 180, 90);
  path.AddArc(box.GetRight() - corner, box.Y, corner, corner, 270, 90);
  path.AddArc(box.GetRight() - corner, box.GetBottom() - corner, corner, corner, 0, 90);
  path.AddArc(box.X, box.GetBottom() - corner, corner, corner, 90, 90);
  path.CloseFigure();
}

// An automatic badge is one colour, so its letter is a hole that shows the taskbar.
bool cuts_out(const IconStyle &style) {
  return style.background == kAutomaticColor && style.kind != "image";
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

// Returns the space left for the content. A letter or symbol is as big without a box as in a
// filled one.
RectF draw_box(Graphics &graphics, const IconRequest &request) {
  const REAL size = static_cast<REAL>(request.size);
  if (const auto key = key_of(request)) {
    draw_key(graphics, *key, request.size);
    const REAL padding = size * 0.16f;
    return RectF(padding, padding / 2, size - 2 * padding, size - key->lip - padding);
  }
  const REAL line = request.style.outline ? std::max(1.0f, std::round(size / 16)) : 0;
  const auto background = parse_color(request.style.background);
  RectF box(line / 2, line / 2, size - line, size - line);
  if (!background && line == 0 && request.style.kind == "image") return box;
  GraphicsPath path;
  add_rounded_box(path, box);
  if (background) {
    const SolidBrush brush(opaque(*background));
    graphics.FillPath(&brush, &path);
  }
  if (line > 0) {
    const Pen pen(text_color(request), line);
    graphics.DrawPath(&pen, &path);
  }
  const REAL padding = line / 2 + size * 0.13f;
  box.Inflate(-padding, -padding);
  return box;
}

struct Glyphs {
  const std::wstring &text;
  const FontFamily &font;
};

std::wstring draw_glyphs(Graphics &graphics, const IconRequest &request, const Glyphs &glyphs) {
  const RectF space = draw_box(graphics, request);
  GraphicsPath path;
  path.AddString(glyphs.text.c_str(), -1, &glyphs.font, FontStyleBold, 100, PointF(0, 0),
                 StringFormat::GenericTypographic());
  RectF bounds;
  path.GetBounds(&bounds);
  if (bounds.Width <= 0 || bounds.Height <= 0) return S_ICON_NO_TEXT;
  const REAL scale = std::min(space.Width / bounds.Width, space.Height / bounds.Height);
  Matrix place;
  place.Translate(space.X + (space.Width - bounds.Width * scale) / 2,
                  space.Y + (space.Height - bounds.Height * scale) / 2);
  place.Scale(scale, scale);
  place.Translate(-bounds.X, -bounds.Y);
  path.Transform(&place);
  const SolidBrush brush(text_color(request));
  if (!cuts_out(request.style)) {
    graphics.FillPath(&brush, &path);
    return {};
  }
  const REAL size = static_cast<REAL>(request.size);
  GraphicsPath badge(FillModeAlternate);
  add_rounded_box(badge, RectF(0, 0, size, size));
  badge.AddPath(&path, FALSE);
  graphics.FillPath(&brush, &badge);
  return {};
}

std::wstring draw_text(Graphics &graphics, const IconRequest &request) {
  if (const auto key = key_of(request); key && key->letter_points > 0) {
    draw_key(graphics, *key, request.size);
    PointF letter[12];
    for (uint32_t i = 0; i < key->letter_points; ++i) {
      letter[i] = PointF(key->letter[i * 2], key->letter[i * 2 + 1]);
    }
    const SolidBrush ink(text_color(request));
    graphics.FillPolygon(&ink, letter, static_cast<INT>(key->letter_points));
    return {};
  }
  const FontFamily font(L"Segoe UI");
  return draw_glyphs(graphics, request, {widen(request.style.value), font});
}

std::wstring draw_symbol(Graphics &graphics, const IconRequest &request) {
  const std::string &code = request.style.value;
  unsigned glyph = 0;
  const auto [stop, error] = std::from_chars(code.data(), code.data() + code.size(), glyph, 16);
  if (error != std::errc{} || stop != code.data() + code.size() || glyph < 0x20 ||
      glyph > 0xFFFF) {
    return fill(S_ICON_BAD_SYMBOL, widen(code));
  }
  const std::wstring text(1, static_cast<wchar_t>(glyph));
  const FontFamily fluent(L"Segoe Fluent Icons");
  if (fluent.IsAvailable()) return draw_glyphs(graphics, request, {text, fluent});
  // Windows 10 has the older font, with the same codes.
  const FontFamily older(L"Segoe MDL2 Assets");
  return draw_glyphs(graphics, request, {text, older});
}

// An address such as `\\\\server\\file`, which a settings file from someone else could hold, would
// send the user's sign-in to that server.
bool has_drive(const std::wstring &path) {
  return path.size() > 2 && path[1] == L':' && (path[2] == L'\\' || path[2] == L'/');
}

std::wstring draw_image(Graphics &graphics, const IconRequest &request) {
  const std::wstring path = widen(request.style.value);
  if (!has_drive(path)) return fill(S_ICON_NO_IMAGE, path);
  Bitmap image(path.c_str());
  if (image.GetLastStatus() != Ok || image.GetWidth() == 0 || image.GetHeight() == 0) {
    return fill(S_ICON_NO_IMAGE, path);
  }
  const RectF space = draw_box(graphics, request);
  const REAL width = static_cast<REAL>(image.GetWidth());
  const REAL height = static_cast<REAL>(image.GetHeight());
  const REAL scale = std::min(space.Width / width, space.Height / height);
  const RectF target(space.X + (space.Width - width * scale) / 2,
                     space.Y + (space.Height - height * scale) / 2, width * scale, height * scale);
  graphics.DrawImage(&image, target);
  return {};
}

void draw_warning(Graphics &graphics, int size) {
  const REAL side = static_cast<REAL>(size) * 0.62f;
  const REAL at = static_cast<REAL>(size) - side;
  const PointF corners[] = {{at + side / 2, at},
                            {at + side, at + side},
                            {at, at + side}};
  const SolidBrush yellow(opaque(0xFFB900));
  const Pen edge(opaque(0x1A1A1A), std::max(1.0f, static_cast<REAL>(size) / 24));
  graphics.FillPolygon(&yellow, corners, 3);
  graphics.DrawPolygon(&edge, corners, 3);
  const SolidBrush dark(opaque(0x1A1A1A));
  const REAL thick = std::max(1.0f, std::round(side * 0.12f));
  const REAL left = std::round(at + (side - thick) / 2);
  graphics.FillRectangle(&dark, left, at + side * 0.36f, thick, side * 0.3f);
  graphics.FillRectangle(&dark, left, at + side * 0.74f, thick, thick);
}

std::wstring draw_content(Graphics &graphics, const IconRequest &request) {
  if (request.style.kind == "image") return draw_image(graphics, request);
  if (request.style.kind == "symbol") return draw_symbol(graphics, request);
  return draw_text(graphics, request);
}

// Returns what went wrong, or an empty string.
std::wstring draw_on(Bitmap &canvas, const IconRequest &request) {
  Graphics graphics(&canvas);
  graphics.SetSmoothingMode(SmoothingModeAntiAlias);
  graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
  graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
  std::wstring problem = draw_content(graphics, request);
  if (!problem.empty()) return problem;
  if (request.warning) draw_warning(graphics, request.size);
  graphics.Flush(FlushIntentionSync);
  return {};
}

}  // namespace

GdiPlus::GdiPlus() {
  const GdiplusStartupInput input;
  if (GdiplusStartup(&token_, &input, nullptr) != Ok) token_ = 0;
}

GdiPlus::~GdiPlus() {
  if (token_) GdiplusShutdown(token_);
}

DrawnIcon draw_icon(const IconRequest &request) {
  Bitmap canvas(request.size, request.size, PixelFormat32bppARGB);
  std::wstring problem = draw_on(canvas, request);
  if (!problem.empty()) return {nullptr, std::move(problem)};
  HICON icon = nullptr;
  if (canvas.GetHICON(&icon) != Ok || !icon) return {nullptr, S_ICON_FAILED};
  return {Icon(icon), {}};
}

DrawnPixels draw_pixels(const IconRequest &request) {
  Bitmap canvas(request.size, request.size, PixelFormat32bppARGB);
  std::wstring problem = draw_on(canvas, request);
  if (!problem.empty()) return {{}, std::move(problem)};
  std::string rgba;
  constexpr char kDigits[] = "0123456789abcdef";
  for (int y = 0; y < request.size; ++y) {
    for (int x = 0; x < request.size; ++x) {
      Color color;
      if (canvas.GetPixel(x, y, &color) != Ok) return {{}, S_ICON_FAILED};
      for (const BYTE part : {color.GetR(), color.GetG(), color.GetB(), color.GetA()}) {
        rgba += kDigits[part >> 4];
        rgba += kDigits[part & 15];
      }
    }
  }
  return {std::move(rgba), {}};
}

}  // namespace vkey
