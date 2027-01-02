#include "icon_renderer.h"

#include "gdi_plus.h"
#include "icon_colors.h"
#include "key_drawing.h"
#include "strings.h"
#include "vkey.h"

#include <shlwapi.h>

#include <charconv>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

namespace vkey {
namespace {

using namespace Gdiplus;

Color opaque(uint32_t rgb) { return Color(0xFF000000u | rgb); }

Color ink_of(const IconRequest &request) {
  return opaque(ink_color(request.style, request.light_taskbar));
}

void add_rounded_box(GraphicsPath &path, const RectF &box) {
  const REAL corner = box.Width * 0.4f;
  path.AddArc(box.X, box.Y, corner, corner, 180, 90);
  path.AddArc(box.GetRight() - corner, box.Y, corner, corner, 270, 90);
  path.AddArc(box.GetRight() - corner, box.GetBottom() - corner, corner, corner, 0, 90);
  path.AddArc(box.X, box.GetBottom() - corner, corner, corner, 90, 90);
  path.CloseFigure();
}

// Returns the space left for the content. A letter or symbol is as big without a box as in a
// filled one.
RectF draw_box(Graphics &graphics, const IconRequest &request) {
  const REAL size = static_cast<REAL>(request.size);
  if (const auto key = key_of(request.style, request.size)) {
    draw_key(graphics, *key, request.size);
    const REAL padding = size * 0.16f;
    return RectF(padding, padding / 2, size - 2 * padding, size - key->lip - padding);
  }
  const REAL line = request.style.outline ? std::max(1.0f, std::round(size / 16)) : 0;
  const auto background = box_color(request.style);
  RectF box(line / 2, line / 2, size - line, size - line);
  if (!background && line == 0 && request.style.kind == "image" && !cuts_out(request.style)) {
    return box;
  }
  GraphicsPath path;
  add_rounded_box(path, box);
  if (background) {
    const SolidBrush brush(opaque(*background));
    graphics.FillPath(&brush, &path);
  }
  if (line > 0) {
    const Pen pen(ink_of(request), line);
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
  const SolidBrush brush(ink_of(request));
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
  if (const auto key = key_of(request.style, request.size); key && key->letter_points > 0) {
    draw_key(graphics, *key, request.size);
    PointF letter[12];
    for (uint32_t i = 0; i < key->letter_points; ++i) {
      letter[i] = PointF(key->letter[i * 2], key->letter[i * 2 + 1]);
    }
    const SolidBrush ink(ink_of(request));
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

struct Releaser {
  void operator()(IUnknown *object) const { object->Release(); }
};

// The picture itself, or with a foreground its shape filled with that color.
void draw_picture(Graphics &graphics, const IconRequest &request, Image &image,
                  const RectF &target) {
  ImageAttributes attributes;
  if (!request.style.foreground.empty()) {
    const Color tint = ink_of(request);
    ColorMatrix fill{};
    fill.m[3][3] = fill.m[4][4] = 1;
    fill.m[4][0] = tint.GetR() / 255.0f;
    fill.m[4][1] = tint.GetG() / 255.0f;
    fill.m[4][2] = tint.GetB() / 255.0f;
    attributes.SetColorMatrix(&fill);
  }
  graphics.DrawImage(&image, target, 0, 0, static_cast<REAL>(image.GetWidth()),
                     static_cast<REAL>(image.GetHeight()), UnitPixel, &attributes);
}

// A badge in the foreground's color with the picture as a hole in it. GDI+ can't take one image out
// of another, so it is done pixel by pixel.
void draw_cut_out(Graphics &graphics, const IconRequest &request, Image &image,
                  const RectF &target) {
  const int size = request.size;
  Bitmap badge(size, size, PixelFormat32bppARGB), hole(size, size, PixelFormat32bppARGB);
  {
    Graphics on(&badge), in(&hole);
    on.SetSmoothingMode(SmoothingModeAntiAlias);
    // As on the canvas this goes to, or the two are half a pixel apart.
    on.SetPixelOffsetMode(PixelOffsetModeHalf);
    in.SetPixelOffsetMode(PixelOffsetModeHalf);
    in.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    GraphicsPath path;
    add_rounded_box(path, RectF(0, 0, static_cast<REAL>(size), static_cast<REAL>(size)));
    const SolidBrush brush(ink_of(request));
    on.FillPath(&brush, &path);
    in.DrawImage(&image, target);
  }
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      Color of_badge, of_hole;
      badge.GetPixel(x, y, &of_badge);
      hole.GetPixel(x, y, &of_hole);
      const int alpha = of_badge.GetA() * (255 - of_hole.GetA()) / 255;
      badge.SetPixel(x, y, Color(static_cast<BYTE>(alpha), of_badge.GetR(), of_badge.GetG(),
                                 of_badge.GetB()));
    }
  }
  graphics.DrawImage(&badge, 0, 0, size, size);
}

std::wstring draw_image(Graphics &graphics, const IconRequest &request) {
  std::vector<uint8_t> png(VK_PICTURE_MAX);
  const size_t length = vk_picture_png(request.style.value.c_str(), png.data());
  if (length == 0) return S_ICON_NO_IMAGE;
  // Declared first, because the image reads from it for as long as it lives.
  const std::unique_ptr<IStream, Releaser> stream(
      SHCreateMemStream(png.data(), static_cast<UINT>(length)));
  if (!stream) return S_ICON_FAILED;
  Bitmap image(stream.get());
  if (image.GetLastStatus() != Ok) return S_ICON_NO_IMAGE;
  const RectF space = draw_box(graphics, request);
  const REAL width = static_cast<REAL>(image.GetWidth());
  const REAL height = static_cast<REAL>(image.GetHeight());
  const REAL scale = std::min(space.Width / width, space.Height / height);
  const RectF target(space.X + (space.Width - width * scale) / 2,
                     space.Y + (space.Height - height * scale) / 2, width * scale, height * scale);
  if (cuts_out(request.style)) {
    draw_cut_out(graphics, request, image, target);
  } else {
    draw_picture(graphics, request, image, target);
  }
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

// At the top, where the warning is not, with a white ring that keeps it apart from the icon.
void draw_newer(Graphics &graphics, int size) {
  const REAL side = static_cast<REAL>(size) * 0.44f;
  const REAL ring = std::max(1.0f, static_cast<REAL>(size) / 16);
  const RectF dot(static_cast<REAL>(size) - side - ring / 2, ring / 2, side, side);
  const SolidBrush blue(opaque(0x0A84FF));
  const Pen edge(opaque(0xFFFFFF), ring);
  graphics.FillEllipse(&blue, dot);
  graphics.DrawEllipse(&edge, dot);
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
  if (request.badge == Badge::Warning) draw_warning(graphics, request.size);
  if (request.badge == Badge::Newer) draw_newer(graphics, request.size);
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
