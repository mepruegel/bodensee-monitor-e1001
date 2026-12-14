// Zeichenbausteine für den Bodensee-Monitor.
//
// Das Mockup ist ein SVG im Browser; hier wird dasselbe Bild mit den
// Zeichenprimitiven von ESPHome erzeugt. Was im SVG <pattern> und clip-path
// erledigen, macht hier eine Scanline-Füllung mit Mustertest je Pixel.
//
// Farben: nirgends COLOR_ON/COLOR_OFF fest verdrahten, sondern immer fg()/bg()
// benutzen. Dadurch kostet das Invertieren (Taste 2) keine Sonderlogik.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "bodensee_geo.h"

// M_PI ist nicht in jedem C++-Standardmodus definiert
constexpr float BS_PI = 3.14159265358979323846f;

namespace bodensee {

using esphome::display::Display;
using esphome::display::TextAlign;
using esphome::display::BaseFont;

// ---------------------------------------------------------------- Farben ---
// Auf diesem Panel ist COLOR_ON schwarze Tinte und COLOR_OFF weiß.
inline bool g_invert = false;
inline Color fg() { return g_invert ? COLOR_OFF : COLOR_ON; }   // Vordergrund
inline Color bg() { return g_invert ? COLOR_ON : COLOR_OFF; }   // Hintergrund

// ---------------------------------------------------------------- Muster ---
// Entspricht STATUS[] im Mockup: 0 ruhig (Punkte), 1 Starkwind, 2 Sturm.
enum Pattern : uint8_t { PAT_DOTS = 0, PAT_WAVE1 = 1, PAT_WAVE2 = 2 };

// Liegt (x,y) auf dem Muster? Die Wellen werden über eine Sinusnäherung
// gerastert, damit sie denen im SVG ähneln (dort Q-Béziers).
inline bool pattern_hit(int x, int y, uint8_t pat) {
  switch (pat) {
    case PAT_DOTS:
      // SVG: 4x4 Raster, 1px Punkt
      return (x & 3) == 0 && (y & 3) == 0;
    case PAT_WAVE1: {
      // SVG: 18x10, flache Welle, Strich 1.3
      const int px = ((x % 18) + 18) % 18;
      const int py = ((y % 10) + 10) % 10;
      const float w = 5.0f - 3.5f * std::sin(px * (2.0f * BS_PI / 18.0f));
      return std::fabs(py - w) < 1.0f;
    }
    case PAT_WAVE2: {
      // SVG: 14x7, dichtere und kräftigere Welle, Strich 2
      const int px = ((x % 14) + 14) % 14;
      const int py = ((y % 7) + 7) % 7;
      const float w = 3.5f - 2.5f * std::sin(px * (2.0f * BS_PI / 14.0f));
      return std::fabs(py - w) < 1.3f;
    }
  }
  return false;
}

// ------------------------------------------------------- Polygonfüllung ---
// Even-odd-Scanline. `clip` (optional) begrenzt die Füllung auf ein zweites
// Polygon - damit entsteht der Effekt von clip-path="url(#lakeclip)":
// die Zonenflächen enden exakt am Seeufer.
inline bool point_in_poly(const Pt *p, int n, float x, float y) {
  bool in = false;
  for (int i = 0, j = n - 1; i < n; j = i++) {
    if (((p[i].y > y) != (p[j].y > y)) &&
        (x < (float) (p[j].x - p[i].x) * (y - p[i].y) / (float) (p[j].y - p[i].y) + p[i].x))
      in = !in;
  }
  return in;
}

// Füllt `poly` mit `pat`; nur Pixel innerhalb von `clip` werden gesetzt.
inline void fill_poly_pattern(Display &it, const Pt *poly, int n, uint8_t pat,
                              int ox, int oy, const Pt *clip = nullptr, int clip_n = 0) {
  int ymin = poly[0].y, ymax = poly[0].y;
  for (int i = 1; i < n; i++) {
    ymin = std::min<int>(ymin, poly[i].y);
    ymax = std::max<int>(ymax, poly[i].y);
  }

  float xs[32];
  for (int y = ymin; y <= ymax; y++) {
    const float yc = y + 0.5f;
    int cnt = 0;
    for (int i = 0, j = n - 1; i < n && cnt < 32; j = i++) {
      const float y0 = poly[i].y, y1 = poly[j].y;
      if ((y0 > yc) == (y1 > yc))
        continue;
      xs[cnt++] = poly[i].x + (yc - y0) * (poly[j].x - poly[i].x) / (y1 - y0);
    }
    if (cnt < 2)
      continue;
    std::sort(xs, xs + cnt);
    for (int k = 0; k + 1 < cnt; k += 2) {
      const int x0 = (int) std::ceil(xs[k]), x1 = (int) std::floor(xs[k + 1]);
      for (int x = x0; x <= x1; x++) {
        if (!pattern_hit(x, y, pat))
          continue;
        if (clip && !point_in_poly(clip, clip_n, x + 0.5f, y + 0.5f))
          continue;
        it.draw_pixel_at(ox + x, oy + y, fg());
      }
    }
  }
}

// Geschlossener Polygonzug (Umriss)
inline void stroke_poly(Display &it, const Pt *p, int n, int ox, int oy, Color c, int w = 1) {
  for (int i = 0; i < n; i++) {
    const Pt &a = p[i], &b = p[(i + 1) % n];
    it.line(ox + a.x, oy + a.y, ox + b.x, oy + b.y, c);
    // Dickerer Strich: parallel versetzt nachziehen
    if (w > 1) {
      it.line(ox + a.x, oy + a.y + 1, ox + b.x, oy + b.y + 1, c);
      it.line(ox + a.x + 1, oy + a.y, ox + b.x + 1, oy + b.y, c);
    }
  }
}

// Gefülltes Polygon ohne Muster (z.B. Insel in Hintergrundfarbe)
inline void fill_poly_solid(Display &it, const Pt *poly, int n, int ox, int oy, Color c) {
  int ymin = poly[0].y, ymax = poly[0].y;
  for (int i = 1; i < n; i++) {
    ymin = std::min<int>(ymin, poly[i].y);
    ymax = std::max<int>(ymax, poly[i].y);
  }
  float xs[32];
  for (int y = ymin; y <= ymax; y++) {
    const float yc = y + 0.5f;
    int cnt = 0;
    for (int i = 0, j = n - 1; i < n && cnt < 32; j = i++) {
      const float y0 = poly[i].y, y1 = poly[j].y;
      if ((y0 > yc) == (y1 > yc))
        continue;
      xs[cnt++] = poly[i].x + (yc - y0) * (poly[j].x - poly[i].x) / (y1 - y0);
    }
    if (cnt < 2)
      continue;
    std::sort(xs, xs + cnt);
    for (int k = 0; k + 1 < cnt; k += 2)
      it.horizontal_line(ox + (int) std::ceil(xs[k]), oy + y,
                         (int) std::floor(xs[k + 1]) - (int) std::ceil(xs[k]) + 1, c);
  }
}

// ------------------------------------------------------------- Striche ----
inline void dashed_line(Display &it, int x0, int y0, int x1, int y1, Color c,
                        int on = 4, int off = 3) {
  const float dx = x1 - x0, dy = y1 - y0;
  const float len = std::sqrt(dx * dx + dy * dy);
  if (len < 1)
    return;
  const float ux = dx / len, uy = dy / len;
  for (float t = 0; t < len; t += on + off) {
    const float e = std::min(t + on, len);
    it.line((int) (x0 + ux * t), (int) (y0 + uy * t),
            (int) (x0 + ux * e), (int) (y0 + uy * e), c);
  }
}

inline void thick_line(Display &it, int x0, int y0, int x1, int y1, Color c, int w) {
  for (int i = -(w / 2); i <= w / 2; i++) {
    // senkrecht zur Hauptrichtung versetzen
    if (std::abs(x1 - x0) >= std::abs(y1 - y0))
      it.line(x0, y0 + i, x1, y1 + i, c);
    else
      it.line(x0 + i, y0, x1 + i, y1, c);
  }
}

inline void thick_circle(Display &it, int cx, int cy, int r, Color c, int w = 1) {
  for (int i = 0; i < w; i++)
    it.circle(cx, cy, r + i, c);
}

// ------------------------------------------------------------ Symbole -----
// Sturmwarnleuchte: ruhig = offener Kreis, Starkwind = 4 Strahlen, Sturm = 8.
inline void beacon(Display &it, int x, int y, uint8_t status) {
  if (status == 0) {
    it.filled_circle(x, y, 4, bg());
    it.circle(x, y, 4, fg());
    return;
  }
  const int n = (status == 1) ? 4 : 8;
  const int r1 = 6, r2 = (status == 1) ? 9 : 10;
  it.filled_circle(x, y, status == 1 ? 4 : 5, fg());
  for (int i = 0; i < n; i++) {
    const float a = (i / (float) n) * 2.0f * BS_PI + BS_PI / n;
    thick_line(it, (int) (x + std::cos(a) * r1), (int) (y + std::sin(a) * r1),
               (int) (x + std::cos(a) * r2), (int) (y + std::sin(a) * r2), fg(), 2);
  }
}

// Windpfeil: zeigt, wohin der Wind weht (wie im Mockup um 180 gedreht)
inline void arrow(Display &it, int x, int y, int dir) {
  const float a = (dir + 180) * BS_PI / 180.0f;
  const float ca = std::cos(a), sa = std::sin(a);
  // Punkt im gedrehten System -> Bildschirm
  auto R = [&](float px, float py, int &ox, int &oy) {
    ox = (int) std::lround(x + px * ca - py * sa);
    oy = (int) std::lround(y + px * sa + py * ca);
  };
  int x0, y0, x1, y1;
  R(0, 6, x0, y0);
  R(0, -5, x1, y1);
  thick_line(it, x0, y0, x1, y1, fg(), 2);
  int ax, ay, bx, by, cx2, cy2;
  R(-3.5f, -2, ax, ay);
  R(0, -7, bx, by);
  R(3.5f, -2, cx2, cy2);
  it.filled_triangle(ax, ay, bx, by, cx2, cy2, fg());
}

// ------------------------------------------------------- Wetter-Icons -----
// Wolke: drei Kreise + Rechteck, außen Kontur, innen ausgespart (wie im SVG).
inline void cloud(Display &it, int x, int y) {
  struct { int dx, dy, r; } C[3] = {{-8, 2, 7}, {1, -4, 9}, {10, 2, 7}};
  for (auto &c : C)
    it.filled_circle(x + c.dx, y + c.dy, c.r + 2, fg());
  it.filled_rectangle(x - 10, y + 2, 22, 9, fg());
  for (auto &c : C)
    it.filled_circle(x + c.dx, y + c.dy, c.r, bg());
  it.filled_rectangle(x - 8, y + 2, 18, 7, bg());
}

inline void sun_icon(Display &it, int x, int y, int r = 7) {
  it.filled_circle(x, y, r, bg());
  thick_circle(it, x, y, r, fg(), 2);
  for (int i = 0; i < 8; i++) {
    const float a = i * BS_PI / 4.0f;
    thick_line(it, (int) (x + std::cos(a) * (r + 3)), (int) (y + std::sin(a) * (r + 3)),
               (int) (x + std::cos(a) * (r + 7)), (int) (y + std::sin(a) * (r + 7)), fg(), 2);
  }
}

enum Icon : uint8_t { IC_SUN = 0, IC_CLOUD, IC_PARTLY, IC_FOG, IC_RAIN, IC_SNOW, IC_STORM };

inline void weather_icon(Display &it, uint8_t type, int x, int y) {
  switch (type) {
    case IC_SUN:
      sun_icon(it, x, y, 8);
      break;
    case IC_CLOUD:
      cloud(it, x, y);
      break;
    case IC_PARTLY:
      sun_icon(it, x - 7, y - 7, 6);
      cloud(it, x + 3, y + 3);
      break;
    case IC_FOG: {
      cloud(it, x, y - 7);
      const int seg[3][3] = {{-12, 12, 10}, {-14, 8, 15}, {-9, 12, 20}};
      for (auto &s : seg)
        thick_line(it, x + s[0], y + s[2] - 4, x + s[1], y + s[2] - 4, fg(), 2);
      break;
    }
    case IC_RAIN: {
      cloud(it, x, y - 5);
      for (int d : {-8, 0, 8})
        thick_line(it, x + d, y + 10, x + d - 3, y + 17, fg(), 2);
      break;
    }
    case IC_SNOW: {
      cloud(it, x, y - 5);
      int i = 0;
      for (int d : {-8, 0, 8}) {
        it.filled_circle(x + d, y + 12 + (i % 2) * 4, 2, fg());
        i++;
      }
      break;
    }
    case IC_STORM: {
      cloud(it, x, y - 5);
      // Blitz als zwei Dreiecke
      it.filled_triangle(x + 1, y + 6, x - 5, y + 14, x + 1, y + 14, fg());
      it.filled_triangle(x, y + 14, x - 3, y + 21, x + 6, y + 11, fg());
      break;
    }
  }
}

// ---------------------------------------------------------------- Text ----
// Text mit Hintergrund-Halo (SVG: paint-order="stroke" stroke="#fff").
// Damit bleiben Ortsnamen über der Schraffur lesbar.
inline void text_halo(Display &it, int x, int y, BaseFont *f, TextAlign a, const char *s, int r = 2) {
  for (int dx = -r; dx <= r; dx++)
    for (int dy = -r; dy <= r; dy++)
      if (dx || dy)
        it.print(x + dx, y + dy, f, bg(), a, s);
  it.print(x, y, f, fg(), a, s);
}

// Zahl mit deutschem Dezimalkomma
inline const char *fmt_dec(char *buf, size_t n, float v, int places) {
  snprintf(buf, n, "%.*f", places, v);
  for (char *p = buf; *p; p++)
    if (*p == '.')
      *p = ',';
  return buf;
}

// Vorzeichen mit echtem Minuszeichen (U+2212), wie im Mockup
inline const char *fmt_signed(char *buf, size_t n, float v, int places) {
  char tmp[24];
  snprintf(tmp, sizeof(tmp), "%.*f", places, std::fabs(v));
  for (char *p = tmp; *p; p++)
    if (*p == '.')
      *p = ',';
  snprintf(buf, n, "%s%s", v < 0 ? "−" : "", tmp);
  return buf;
}

// ------------------------------------------------------- Pegel-Rechnung ---
// Entspricht mean()/base()/cur() im Mockup.
inline float pegel_mean(float d) {
  const float m = d / 30.42f - 0.5f;
  const int i = (int) std::floor(m);
  const float t = m - i;
  const float a = MONTH_MEAN[((i % 12) + 12) % 12];
  const float b = MONTH_MEAN[(((i + 1) % 12) + 12) % 12];
  return a + (b - a) * (1 - std::cos(BS_PI * t)) / 2;
}

inline float pegel_base(float d) {
  return pegel_mean(d) - 0.03f + 0.05f * std::sin(d / 29.0f) + 0.02f * std::sin(d / 6.0f);
}

// Szenario-Verlauf: Grundkurve plus Gauß-Beule (Hochwasser/Niedrigwasser)
inline float pegel_cur(float d, int today, float off, int c, int w) {
  const float e = (d - (today + c)) / (float) w;
  return pegel_base(d) + off * std::exp(-(e * e));
}

}  // namespace bodensee
