// Seitenaufbau des Bodensee-Monitors: Kopf, Karte, Vorhersage, rechte Spalte.
// Gliederung und Koordinaten stammen 1:1 aus dem Mockup (800x480).
#pragma once

#include "bodensee_draw.h"

namespace bodensee {

// ------------------------------------------------------------- Zustand ---
// Alle anzeigbaren Werte an einem Ort. Wird aus den Szenarien oder aus der
// Web-UI gefüllt, damit beide Wege denselben Zeichencode benutzen.
struct State {
  char date[40] = "";
  char upd[24] = "";      // kommt aus der Web-UI, darf etwas länger sein
  int16_t day = 316;

  float pegel = 3.0f;      // m
  int16_t trend = 0;       // cm / 24 h
  int16_t diff = 0;        // cm gegenüber Monatsmittel
  float pg_off = 0.0f;     // Szenario-Beule für die Jahreskurve
  int16_t pg_c = 0, pg_w = 30;

  float wt[14] = {};       // Wassertemperatur, 14 Tage
  Zone z[3] = {};          // West / Mitte / Ost

  char waves[16] = "";
  char foehn[20] = "";
  char alpen[20] = "";
  char sun[20] = "";

  struct FC {
    char name[12];
    uint8_t icon;
    int8_t hi, lo;
    char detail[28];
  } fc[4] = {};
};

inline State g_state;

// Szenario in den Zustand übernehmen
inline void load_scenario(int idx) {
  const Scenario &s = SCENARIOS[(idx % SCENARIO_N + SCENARIO_N) % SCENARIO_N];
  State &st = g_state;
  snprintf(st.date, sizeof(st.date), "%s", s.date);
  snprintf(st.upd, sizeof(st.upd), "%s", s.upd);
  st.day = s.day;
  st.pg_off = s.pg_off;
  st.pg_c = s.pg_c;
  st.pg_w = s.pg_w;

  for (int i = 0; i < 14; i++)
    st.wt[i] = s.wt[i];
  for (int i = 0; i < 3; i++)
    st.z[i] = s.z[i];

  snprintf(st.waves, sizeof(st.waves), "%s", s.waves);
  snprintf(st.foehn, sizeof(st.foehn), "%s", s.foehn);
  snprintf(st.alpen, sizeof(st.alpen), "%s", s.alpen);
  snprintf(st.sun, sizeof(st.sun), "%s", s.sun);

  for (int i = 0; i < 4; i++) {
    snprintf(st.fc[i].name, sizeof(st.fc[i].name), "%s", s.fc[i].name);
    st.fc[i].icon = s.fc[i].icon;
    st.fc[i].hi = s.fc[i].hi;
    st.fc[i].lo = s.fc[i].lo;
    snprintf(st.fc[i].detail, sizeof(st.fc[i].detail), "%s", s.fc[i].detail);
  }

  // Pegelwerte aus der Kurve ableiten (wie setScenario() im Mockup)
  const float now = pegel_cur(st.day, st.day, st.pg_off, st.pg_c, st.pg_w);
  const float yest = pegel_cur(st.day - 1, st.day, st.pg_off, st.pg_c, st.pg_w);
  st.pegel = now;
  st.diff = (int16_t) std::lround((now - pegel_mean(st.day)) * 100);
  st.trend = (int16_t) std::lround((now - yest) * 100);
}

// ---------------------------------------------------------------- Fonts ---
// Werden in der YAML gesetzt, bevor gezeichnet wird.
struct Fonts {
  BaseFont *h1, *pill, *date;                        // Kopfzeile
  BaseFont *zone, *status, *detail, *city, *temp;    // Karte
  BaseFont *fc_day, *fc_hi, *fc_lo, *fc_det;         // Vorhersage
  BaseFont *label, *big, *unit, *trend, *small;      // rechte Spalte
  BaseFont *tile_k, *tile_v, *tiny;
};
inline Fonts F;

// Wassertemperatur mitten im See anzeigen? Über die Web-UI schaltbar.
inline bool g_show_lake_temp = true;

constexpr const char *ZNAME[3] = {"WEST", "MITTE", "OST"};
constexpr const char *STATUS_T[3] = {"ruhig", "Starkwind", "STURM"};
constexpr const char *STATUS_D[3] = {"", "40×/min", "90×/min"};
constexpr const char *MONTH_NAME[12] = {"Januar", "Februar", "März", "April",
                                        "Mai", "Juni", "Juli", "August",
                                        "September", "Oktober", "November", "Dezember"};
constexpr const char *DIRNAME[8] = {"N", "NO", "O", "SO", "S", "SW", "W", "NW"};

inline const char *dir_name(int d) { return DIRNAME[((int) std::lround(d / 45.0f)) % 8]; }
inline int month_of(int d) { return std::min(11, (int) (d / 30.42f)); }

// ------------------------------------------------------------ Kopfzeile ---
// Keine schwarze Fläche: eine ruhige Leiste, nur durch einen Strich vom
// Inhalt getrennt.
inline void draw_header(Display &it) {
  const State &st = g_state;

  it.print(16, 26, F.h1, fg(), TextAlign::BASELINE_LEFT, "BODENSEE");
  it.print(784, 25, F.date, fg(), TextAlign::BASELINE_RIGHT, st.date);

  // Trennstrich unter der Leiste
  thick_line(it, 0, 37, 800, 37, fg(), 2);

  int worst = 0;
  for (auto &z : st.z)
    worst = std::max<int>(worst, z.status);

  if (worst == 0) {
    it.print(400, 25, F.pill, fg(), TextAlign::BASELINE_CENTER,
             "keine Wind- oder Sturmwarnung");
    return;
  }

  // Betroffene Bereiche sammeln
  char where[40] = "";
  int hits = 0;
  for (int i = 0; i < 3; i++)
    if (st.z[i].status == worst)
      hits++;
  if (hits == 3) {
    snprintf(where, sizeof(where), "GANZER SEE");
  } else {
    for (int i = 0; i < 3; i++) {
      if (st.z[i].status != worst)
        continue;
      if (where[0])
        strncat(where, " + ", sizeof(where) - strlen(where) - 1);
      strncat(where, ZNAME[i], sizeof(where) - strlen(where) - 1);
    }
  }

  char label[72];
  snprintf(label, sizeof(label), "%s · %s",
           worst == 2 ? "STURMWARNUNG" : "STARKWINDWARNUNG", where);

  // Warnung als gefüllte Pille: hebt sich jetzt gegen die helle Leiste ab.
  // Breite aus der echten Textbreite, nicht geschätzt.
  int tx, ty, tw, th;
  it.get_text_bounds(0, 0, label, F.pill, TextAlign::TOP_LEFT, &tx, &ty, &tw, &th);
  const int w = tw + 62;
  const int x0 = 400 - w / 2;
  it.filled_rectangle(x0, 7, w, 24, fg());
  it.filled_circle(x0 + 12, 19, 12, fg());
  it.filled_circle(x0 + w - 12, 19, 12, fg());

  // In der gefüllten Pille sind die Farben vertauscht
  g_invert = !g_invert;
  beacon(it, x0 + 20, 19, worst);
  g_invert = !g_invert;

  it.print(x0 + 38, 24, F.pill, bg(), TextAlign::BASELINE_LEFT, label);
}

// ---------------------------------------------------------------- Karte ---
// Zeichnet in den Bereich unterhalb der Kopfzeile (Versatz oy = 38).
inline void draw_map(Display &it, int oy) {
  const State &st = g_state;

  // Wasserflächen je Warnbereich, am Seeufer abgeschnitten
  for (int i = 0; i < 3; i++)
    fill_poly_pattern(it, ZONES[i], ZONE_N[i], st.z[i].status, 0, oy, LAKE, LAKE_N);

  // Bereichsgrenzen: heller Trenner, darauf gestrichelt
  for (auto &L : ZONE_LINE) {
    thick_line(it, L[0].x, oy + L[0].y, L[1].x, oy + L[1].y, bg(), 4);
    dashed_line(it, L[0].x, oy + L[0].y, L[1].x, oy + L[1].y, fg());
  }

  // Uferlinie und Insel
  stroke_poly(it, LAKE, LAKE_N, 0, oy, fg(), 2);
  fill_poly_solid(it, ISLAND, ISLAND_N, 0, oy, bg());
  stroke_poly(it, ISLAND, ISLAND_N, 0, oy, fg(), 1);

  // Orte
  for (int i = 0; i < CITY_N; i++) {
    const City &c = CITIES[i];
    it.filled_circle(c.px, oy + c.py, 3, bg());
    it.circle(c.px, oy + c.py, 3, fg());
    const TextAlign a = c.anchor == 0   ? TextAlign::BASELINE_LEFT
                        : c.anchor == 1 ? TextAlign::BASELINE_CENTER
                                        : TextAlign::BASELINE_RIGHT;
    text_halo(it, c.tx, oy + c.ty, F.city, a, c.name);
  }

  // Wassertemperatur mitten im See. Deutlich kleiner als vorher; über die
  // Web-UI ganz abschaltbar - der Wert steht ohnehin auch in der rechten Spalte.
  if (g_show_lake_temp) {
    char buf[16];
    char t[20];
    snprintf(t, sizeof(t), "%s°", fmt_dec(buf, sizeof(buf), st.wt[13], 1));
    text_halo(it, 372, oy + 232, F.temp, TextAlign::BASELINE_CENTER, t, 3);
  }

  // Statusblöcke an ihrer Zone
  // Die Blöcke sind durch die größere Überschrift höher geworden; etwas
  // weiter oben ansetzen, damit sie im Weißraum bleiben.
  // WEST sitzt tiefer, damit der Block nicht ans Ufer stößt und im Weißraum
  // unter dem Überlinger See steht.
  const int bx[3] = {34, 296, 434};
  const int by[3] = {210, 52, 142};
  for (int i = 0; i < 3; i++) {
    const Zone &z = st.z[i];
    int x = bx[i];
    const int y = oy + by[i];

    char d[40];
    if (STATUS_D[z.status][0])
      snprintf(d, sizeof(d), "%s %d Bft · %s", dir_name(z.dir), z.bft, STATUS_D[z.status]);
    else
      snprintf(d, sizeof(d), "%s %d Bft", dir_name(z.dir), z.bft);

    // Der Ost-Block sitzt dicht an der rechten Spalte: wenn die Detailzeile
    // über die Trennlinie liefe, den ganzen Block so weit nach links rücken,
    // dass er gerade noch passt.
    int tx, ty, tw, th;
    it.get_text_bounds(0, 0, d, F.detail, TextAlign::TOP_LEFT, &tx, &ty, &tw, &th);
    const int right = x + 18 + tw;
    if (right > 540)
      x -= right - 540;

    // Überschrift größer, darunter ein Akzentstrich über die Blockbreite
    it.print(x, y + 13, F.zone, fg(), TextAlign::BASELINE_LEFT, ZNAME[i]);
    int zx, zy, zw, zh;
    it.get_text_bounds(0, 0, ZNAME[i], F.zone, TextAlign::TOP_LEFT, &zx, &zy, &zw, &zh);
    const int rule = std::max(zw, 18 + tw);
    thick_line(it, x, y + 19, x + rule, y + 19, fg(), 2);

    // Mehr Luft zwischen Überschrift und Status
    beacon(it, x + 6, y + 36, z.status);
    it.print(x + 18, y + 40, F.status, fg(), TextAlign::BASELINE_LEFT, STATUS_T[z.status]);
    arrow(it, x + 6, y + 53, z.dir);
    it.print(x + 18, y + 57, F.detail, fg(), TextAlign::BASELINE_LEFT, d);
  }
}

// ----------------------------------------------------------- Vorhersage ---
inline void draw_forecast(Display &it) {
  const State &st = g_state;
  thick_line(it, 0, 374, 546, 374, fg(), 2);

  for (int i = 0; i < 4; i++) {
    const auto &d = st.fc[i];
    const int cx = 68 + i * 135;
    if (i)
      dashed_line(it, i * 135, 386, i * 135, 468, fg(), 1, 3);

    it.print(cx, 394, F.fc_day, fg(), TextAlign::BASELINE_CENTER, d.name);
    weather_icon(it, d.icon, cx - 26, 426);

    char tmp[12], hi[16], lo[16];
    snprintf(hi, sizeof(hi), "%s°", fmt_signed(tmp, sizeof(tmp), d.hi, 0));
    it.print(cx + 2, 432, F.fc_hi, fg(), TextAlign::BASELINE_LEFT, hi);

    // Tiefstwert rechts daneben: echte Breite des Hochwerts nutzen
    int tx, ty, tw, th;
    it.get_text_bounds(0, 0, hi, F.fc_hi, TextAlign::TOP_LEFT, &tx, &ty, &tw, &th);
    snprintf(lo, sizeof(lo), "%s°", fmt_signed(tmp, sizeof(tmp), d.lo, 0));
    // Beim letzten Tag darf der Tiefstwert nicht in die rechte Spalte laufen
    int lx, ly, lw, lh;
    it.get_text_bounds(0, 0, lo, F.fc_lo, TextAlign::TOP_LEFT, &lx, &ly, &lw, &lh);
    const int lo_x = std::min(cx + 8 + tw, 540 - lw);
    it.print(lo_x, 432, F.fc_lo, fg(), TextAlign::BASELINE_LEFT, lo);

    it.print(cx, 463, F.fc_det, fg(), TextAlign::BASELINE_CENTER, d.detail);
  }
}

// -------------------------------------------------------- rechte Spalte ---
inline void draw_panel(Display &it) {
  const State &st = g_state;
  const int X = 556, R = 790;
  thick_line(it, 546, 38, 546, 480, fg(), 2);

  // buf2 muss die längste Zeile fassen: "-999 cm unter dem Mittel für September"
  char buf[24], buf2[64];

  // --- Pegel ---
  it.print(X, 60, F.label, fg(), TextAlign::BASELINE_LEFT, "PEGEL KONSTANZ");
  fmt_dec(buf, sizeof(buf), st.pegel, 2);
  it.print(X, 100, F.big, fg(), TextAlign::BASELINE_LEFT, buf);
  int tx, ty, tw, th;
  it.get_text_bounds(0, 0, buf, F.big, TextAlign::TOP_LEFT, &tx, &ty, &tw, &th);
  it.print(X + tw + 4, 100, F.unit, fg(), TextAlign::BASELINE_LEFT, "m");

  // Trend mit Dreieck
  if (st.trend == 0)
    snprintf(buf2, sizeof(buf2), "±0 cm");
  else
    snprintf(buf2, sizeof(buf2), "%s%d cm", st.trend > 0 ? "+" : "−", std::abs(st.trend));
  it.get_text_bounds(0, 0, buf2, F.trend, TextAlign::TOP_LEFT, &tx, &ty, &tw, &th);
  const int ax = R - tw - 14;
  if (st.trend > 0)
    it.filled_triangle(ax, 86, ax + 6, 77, ax + 12, 86, fg());
  else if (st.trend < 0)
    it.filled_triangle(ax, 77, ax + 6, 86, ax + 12, 77, fg());
  it.print(R, 86, F.trend, fg(), TextAlign::BASELINE_RIGHT, buf2);
  it.print(R, 100, F.small, fg(), TextAlign::BASELINE_RIGHT, "in 24 h");

  snprintf(buf2, sizeof(buf2), "%d cm %s dem Mittel für %s", std::abs(st.diff),
           st.diff < 0 ? "unter" : "über", MONTH_NAME[month_of(st.day)]);
  it.print(X, 118, F.small, fg(), TextAlign::BASELINE_LEFT, buf2);

  // --- Jahresgang ---
  float vmax = 4.2f;
  for (int d = 0; d <= st.day; d++)
    vmax = std::max(vmax, pegel_cur(d, st.day, st.pg_off, st.pg_c, st.pg_w) + 0.1f);
  const float vmin = 2.5f;
  const int cx0 = 578, cx1 = R, cy0 = 132, cy1 = 226;
  auto px = [&](float d) { return cx0 + (cx1 - cx0) * d / 365.0f; };
  auto py = [&](float v) { return cy1 - (cy1 - cy0) * (v - vmin) / (vmax - vmin); };

  for (float v : {3.0f, 3.5f, 4.0f, 4.5f, 5.0f}) {
    if (v >= vmax)
      continue;
    dashed_line(it, cx0, (int) py(v), cx1, (int) py(v), fg(), 1, 3);
    fmt_dec(buf, sizeof(buf), v, 1);
    it.print(cx0 - 4, (int) py(v) + 3, F.tiny, fg(), TextAlign::BASELINE_RIGHT, buf);
  }
  it.line(cx0, cy1, cx1, cy1, fg());

  // Mittelkurve (gestrichelt) und Jahreskurve (durchgezogen)
  for (int d = 0; d < 365; d += 3) {
    const int x1 = (int) px(d), y1 = (int) py(pegel_mean(d));
    const int x2 = (int) px(d + 3), y2 = (int) py(pegel_mean(d + 3));
    if ((d / 3) % 2 == 0)
      it.line(x1, y1, x2, y2, fg());
  }
  for (int d = 0; d < st.day; d += 2) {
    const int x1 = (int) px(d);
    const int y1 = (int) py(pegel_cur(d, st.day, st.pg_off, st.pg_c, st.pg_w));
    const int x2 = (int) px(std::min(d + 2, (int) st.day));
    const int y2 = (int) py(pegel_cur(std::min(d + 2, (int) st.day), st.day,
                                      st.pg_off, st.pg_c, st.pg_w));
    thick_line(it, x1, y1, x2, y2, fg(), 2);
  }
  it.filled_circle((int) px(st.day), (int) py(st.pegel), 4, fg());
  it.circle((int) px(st.day), (int) py(st.pegel), 5, bg());

  const char *MI = "JFMAMJJASOND";
  for (int i = 0; i < 12; i++) {
    char m[2] = {MI[i], 0};
    it.print((int) px(i * 30.42f + 15), cy1 + 13, F.tiny, fg(), TextAlign::BASELINE_CENTER, m);
  }

  // Legende
  thick_line(it, X, cy1 + 25, X + 16, cy1 + 25, fg(), 2);
  it.print(X + 20, cy1 + 28, F.tiny, fg(), TextAlign::BASELINE_LEFT, "2026");
  dashed_line(it, X + 56, cy1 + 25, X + 72, cy1 + 25, fg());
  it.print(X + 76, cy1 + 28, F.tiny, fg(), TextAlign::BASELINE_LEFT, "langjähriges Mittel");

  // --- Wassertemperatur, 14 Tage ---
  it.line(X, 266, R, 266, fg());
  it.print(X, 284, F.label, fg(), TextAlign::BASELINE_LEFT, "WASSERTEMPERATUR · 14 TAGE");

  float tmin = st.wt[0], tmax = st.wt[0];
  for (float v : st.wt) {
    tmin = std::min(tmin, v);
    tmax = std::max(tmax, v);
  }
  tmin -= 0.3f;
  tmax += 0.3f;
  const int sx0 = X, sx1 = 724, sy0 = 294, sy1 = 324;
  auto spx = [&](int i) { return sx0 + (sx1 - sx0) * i / 13; };
  auto spy = [&](float v) {
    return (tmax - tmin) < 0.01f ? (sy0 + sy1) / 2
                                 : sy1 - (int) ((sy1 - sy0) * (v - tmin) / (tmax - tmin));
  };
  for (int i = 0; i < 13; i++)
    thick_line(it, spx(i), spy(st.wt[i]), spx(i + 1), spy(st.wt[i + 1]), fg(), 2);
  it.filled_circle(spx(0), spy(st.wt[0]), 2, fg());
  it.filled_circle(spx(13), spy(st.wt[13]), 3, fg());

  snprintf(buf2, sizeof(buf2), "%s°", fmt_dec(buf, sizeof(buf), st.wt[0], 1));
  it.print(spx(0) + 6, spy(st.wt[0]) + (st.wt[0] > st.wt[13] ? 3 : 10), F.tiny, fg(),
           TextAlign::BASELINE_LEFT, buf2);

  const float dT = st.wt[13] - st.wt[0];
  // fmt_signed setzt bei negativen Werten schon ein Minus, daher nur das Plus ergänzen
  snprintf(buf2, sizeof(buf2), "%s%s°", dT >= 0 ? "+" : "",
           fmt_signed(buf, sizeof(buf), std::fabs(dT), 1));
  it.print(R, 316, F.tile_v, fg(), TextAlign::BASELINE_RIGHT, buf2);
  it.print(R, 330, F.tiny, fg(), TextAlign::BASELINE_RIGHT, "in 14 Tagen");

  // --- Kacheln ---
  it.line(X, 342, R, 342, fg());
  const char *keys[4] = {"SONNE", "WELLENHÖHE", "FÖHN", "ALPENSICHT"};
  const char *vals[4] = {st.sun, st.waves, st.foehn, st.alpen};
  for (int i = 0; i < 4; i++) {
    const int tx2 = X + (i % 2) * 122;
    const int ty2 = 364 + (i / 2) * 58;
    it.print(tx2, ty2, F.tile_k, fg(), TextAlign::BASELINE_LEFT, keys[i]);
    it.print(tx2, ty2 + 22, F.tile_v, fg(), TextAlign::BASELINE_LEFT, vals[i]);
  }
  dashed_line(it, X + 116, 352, X + 116, 450, fg(), 1, 3);

  // st.upd kommt aus der Web-UI. Die Längenangabe im Format sagt dem Compiler,
  // dass hier höchstens sizeof(st.upd)-1 Zeichen landen - sonst nimmt er das
  // Schlimmste an und warnt über mögliches Abschneiden.
  char upd_line[16 + sizeof(st.upd)];
  snprintf(upd_line, sizeof(upd_line), "aktualisiert %.*s",
           (int) (sizeof(st.upd) - 1), st.upd);
  it.print(R, 473, F.tiny, fg(), TextAlign::BASELINE_RIGHT, upd_line);
}

// ------------------------------------------------------------- gesamt ----
inline void draw_all(Display &it) {
  it.fill(bg());
  draw_header(it);
  draw_map(it, 38);
  draw_forecast(it);
  draw_panel(it);
}

}  // namespace bodensee
