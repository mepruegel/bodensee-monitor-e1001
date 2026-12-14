// Echte Daten aus Home Assistant in den Anzeigezustand übernehmen.
//
// Der ESP kann kein JSON parsen, und die HA-Vorhersage ist eine Liste von
// Dicts. Deshalb bereitet HA die Werte auf und schickt sie als kurze Strings
// mit festen Trennzeichen; hier werden sie nur noch zerlegt.
//
// Wird nichts geschickt, bleiben die Mock-Szenarien stehen - das Gerät zeigt
// also auch ohne HA etwas Sinnvolles, und die Web-UI bleibt als Prüfstand nutzbar.
#pragma once

#include <cstdlib>
#include <cstring>

#include "bodensee_layout.h"

namespace bodensee {

// Sind schon echte Daten aus Home Assistant angekommen? Dann wird das
// Mock-Szenario nicht mehr darübergeladen (siehe wake_cycle).
//
// ACHTUNG: Das Flag liegt wie g_state im normalen RAM und ueberlebt Deep Sleep
// nicht. Nach jedem Aufwachen zeigt das Geraet deshalb zunaechst wieder
// Szenario-Werte, bis HA das naechste Mal sendet. Das ist hinnehmbar, weil
// g_state selbst ohnehin verloren ginge - mit Deep Sleep muesste der komplette
// Zustand in den RTC-Speicher, nicht nur dieses Bit.
inline bool g_have_live_data = false;

// ------------------------------------------------------------- Zerlegen ---
// Teilt `src` an `sep` und schreibt die Felder in `out`. Gibt die Anzahl
// zurück. Schreibt nie über `max` hinaus und lässt `src` unangetastet.
inline int split(const char *src, char sep, char out[][32], int max) {
  if (src == nullptr)
    return 0;
  int n = 0;
  const char *p = src;
  while (n < max) {
    const char *e = strchr(p, sep);
    const size_t len = e ? (size_t) (e - p) : strlen(p);
    const size_t cp = len < 31 ? len : 31;
    memcpy(out[n], p, cp);
    out[n][cp] = '\0';
    n++;
    if (!e)
      break;
    p = e + 1;
  }
  return n;
}

// "2,2,1" -> drei Zahlen. Fehlende Felder bleiben unverändert.
inline void parse_triplet(const char *s, int *a, int *b, int *c) {
  char f[4][32];
  const int n = split(s, ',', f, 4);
  if (n > 0 && f[0][0]) *a = atoi(f[0]);
  if (n > 1 && f[1][0]) *b = atoi(f[1]);
  if (n > 2 && f[2][0]) *c = atoi(f[2]);
}

// Text sicher in ein festes Feld kopieren (nur wenn etwas da ist)
template<size_t N> inline void set_text(char (&dst)[N], const std::string &v) {
  if (v.empty())
    return;
  snprintf(dst, N, "%s", v.c_str());
}

// ------------------------------------------------- Lage und Messwerte ----
// Wird von der API-Aktion `set_conditions` aufgerufen. Leere Strings und
// NaN bedeuten "nicht ändern" - so kann HA auch nur einzelne Werte schicken.
inline void apply_conditions(float pegel, float trend, float wtemp,
                             const std::string &zones, const std::string &bft,
                             const std::string &dirs, const std::string &waves,
                             const std::string &foehn, const std::string &alpen,
                             const std::string &sun, const std::string &date,
                             const std::string &upd) {
  State &st = g_state;

  if (!std::isnan(pegel) && pegel > 0) {
    st.pegel = pegel;
    // Abweichung vom langjährigen Monatsmittel neu bestimmen
    st.diff = (int16_t) std::lround((st.pegel - pegel_mean(st.day)) * 100);
  }
  if (!std::isnan(trend))
    st.trend = (int16_t) std::lround(trend);

  if (!std::isnan(wtemp) && wtemp > -50) {
    // Letzten Punkt setzen und die 14-Tage-Kurve darauf zulaufen lassen,
    // solange HA keine echte Historie liefert.
    const float d = wtemp - st.wt[13];
    for (int i = 0; i < 14; i++)
      st.wt[i] += d * (i / 13.0f);
  }

  if (!zones.empty()) {
    int a = st.z[0].status, b = st.z[1].status, c = st.z[2].status;
    parse_triplet(zones.c_str(), &a, &b, &c);
    st.z[0].status = (uint8_t) std::min(2, std::max(0, a));
    st.z[1].status = (uint8_t) std::min(2, std::max(0, b));
    st.z[2].status = (uint8_t) std::min(2, std::max(0, c));
  }
  if (!bft.empty()) {
    int a = st.z[0].bft, b = st.z[1].bft, c = st.z[2].bft;
    parse_triplet(bft.c_str(), &a, &b, &c);
    st.z[0].bft = (uint8_t) std::min(12, std::max(0, a));
    st.z[1].bft = (uint8_t) std::min(12, std::max(0, b));
    st.z[2].bft = (uint8_t) std::min(12, std::max(0, c));
  }
  if (!dirs.empty()) {
    int a = st.z[0].dir, b = st.z[1].dir, c = st.z[2].dir;
    parse_triplet(dirs.c_str(), &a, &b, &c);
    st.z[0].dir = (int16_t) a;
    st.z[1].dir = (int16_t) b;
    st.z[2].dir = (int16_t) c;
  }

  set_text(st.waves, waves);
  set_text(st.foehn, foehn);
  set_text(st.alpen, alpen);
  set_text(st.sun, sun);
  set_text(st.date, date);
  set_text(st.upd, upd);

  g_have_live_data = true;
}

// ------------------------------------------------------------ Vorhersage --
// Format: vier Tage, getrennt durch '|', je Tag fünf Felder durch ',':
//   Name,Icon,Hoch,Tief,Detail
// Beispiel: "HEUTE,storm,30,17,W 8 Bft · 22 mm|SAMSTAG,rain,23,15,W 5 Bft"
// Das Detailfeld darf kein ',' und kein '|' enthalten - HA ersetzt sie.
inline uint8_t icon_from_name(const char *s) {
  struct { const char *n; uint8_t v; } M[] = {
    {"sun", IC_SUN}, {"clear", IC_SUN}, {"sunny", IC_SUN},
    {"cloud", IC_CLOUD}, {"cloudy", IC_CLOUD},
    {"partly", IC_PARTLY}, {"partlycloudy", IC_PARTLY},
    {"fog", IC_FOG}, {"rain", IC_RAIN}, {"pouring", IC_RAIN},
    {"snow", IC_SNOW}, {"snowy", IC_SNOW},
    {"storm", IC_STORM}, {"lightning", IC_STORM}, {"lightning-rainy", IC_STORM},
  };
  for (auto &m : M)
    if (strcmp(s, m.n) == 0)
      return m.v;
  return IC_CLOUD;
}

inline void apply_forecast(const std::string &data) {
  if (data.empty())
    return;
  // Erst an '|' trennen - dafür reicht split() nicht, die Tage sind länger.
  const char *p = data.c_str();
  int di = 0;
  while (di < 4 && *p) {
    const char *e = strchr(p, '|');
    const size_t len = e ? (size_t) (e - p) : strlen(p);
    char one[96];
    const size_t cp = len < sizeof(one) - 1 ? len : sizeof(one) - 1;
    memcpy(one, p, cp);
    one[cp] = '\0';

    char f[6][32];
    const int n = split(one, ',', f, 6);
    if (n >= 5) {
      auto &d = g_state.fc[di];
      snprintf(d.name, sizeof(d.name), "%.*s", (int) sizeof(d.name) - 1, f[0]);
      d.icon = icon_from_name(f[1]);
      d.hi = (int8_t) atoi(f[2]);
      d.lo = (int8_t) atoi(f[3]);
      snprintf(d.detail, sizeof(d.detail), "%.*s", (int) sizeof(d.detail) - 1, f[4]);
      di++;
    }
    if (!e)
      break;
    p = e + 1;
  }
  g_have_live_data = true;
}

}  // namespace bodensee
