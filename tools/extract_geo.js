// Extrahiert Geometrie + Szenarien aus dem Mockup-HTML und schreibt bodensee_geo.h.
// Die Mockup-Skripte werden dabei wirklich ausgeführt, damit Projektion und
// Polygon-Schnitt exakt dieselben Zahlen liefern wie im Browser.
const fs = require('fs');
const vm = require('vm');

const SRC = process.argv[2];
const OUT = process.argv[3];
const html = fs.readFileSync(SRC, 'utf8');
const script = html.match(/<script>([\s\S]*)<\/script>/)[1];

// Nur den datenbezogenen Teil ausführen: alles vor der Karte. Die Zeichen-Helfer
// dazwischen sind harmlos (reine Funktionsdefinitionen), liefern aber MM mit.
const head = script.split('// ---------- Karte ----------')[0];
const ctx = { Math, console };
vm.createContext(ctx);
// `const` im VM-Skript bleibt lexikalisch, landet also nicht auf dem Context.
// Darum die gebrauchten Werte am Ende explizit herausreichen.
const EXPORT = ';globalThis.__out={LAKE,ISLAND,ZONES,L1,L2,SCEN,P,MM};';
vm.runInContext(head + EXPORT, ctx);

const { LAKE, ISLAND, ZONES, L1, L2, SCEN, P, MM } = ctx.__out;

// SVG-Pfad "M x,y L x,y ... Z" -> Punktliste
function parsePath(d) {
  return [...d.matchAll(/(-?[\d.]+),(-?[\d.]+)/g)].map(m => [parseFloat(m[1]), parseFloat(m[2])]);
}
let lake = parsePath(LAKE);
const island = parsePath(ISLAND);

// Die Landzunge im Rheindelta vor Bregenz (eine schmale Nehrung, die weit in
// den See ragt) steht nicht auf jeder Karte und wirkt im 1-Bit-Raster wie ein
// Zeichenfehler. Sie wird durch die vereinfachte Uferlinie ersetzt: alle Punkte
// zwischen Ein- und Austritt werden verworfen und direkt verbunden.
//
// Erkennung über die Form statt über feste Indizes, damit es eine Änderung am
// Mockup übersteht: gesucht ist ein Hin-und-zurück - die Uferlinie läuft zu
// einer Spitze hinaus und kehrt dicht daneben wieder um. Genau das ist eine
// Nehrung; eine echte Halbinsel wie Lindau ist dabei deutlich breiter und
// wird nicht erfasst.
function smoothSpit(pts, box, opt) {
  const inBox = p => p[0] >= box[0] && p[0] <= box[2] && p[1] >= box[1] && p[1] <= box[3];
  const d2 = (p, q) => (p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2;
  let best = null;
  for (let a = 0; a < pts.length; a++) {
    if (!inBox(pts[a])) continue;
    for (let b = a + 4; b < Math.min(a + opt.maxPts, pts.length); b++) {
      if (!inBox(pts[b])) continue;
      // Anfang und Ende müssen nah beieinander liegen (schmaler Hals)
      const neck = Math.sqrt(d2(pts[a], pts[b]));
      if (neck > opt.maxNeck) continue;
      // und der Abschnitt dazwischen muss weit hinausragen
      let reach = 0;
      for (let k = a + 1; k < b; k++)
        reach = Math.max(reach, Math.sqrt(d2(pts[k], pts[a])));
      if (reach < opt.minReach) continue;
      const score = reach - neck;
      if (!best || score > best.score)
        best = { a, b, neck, reach, score };
    }
  }
  if (!best) return { pts, info: 'keine Landzunge gefunden' };
  const out = pts.slice(0, best.a + 1).concat(pts.slice(best.b));
  return {
    pts: out,
    info: `Landzunge geglaettet: Punkte ${best.a}-${best.b} ` +
          `(${best.b - best.a - 1} entfernt, Auslauf ${best.reach.toFixed(1)} px, ` +
          `Hals ${best.neck.toFixed(1)} px)`
  };
}
// Suchfenster: Rheindelta vor Bregenz (rechte untere Ecke der Karte)
const sp = smoothSpit(lake, [455, 265, 500, 300],
                      { maxPts: 20, maxNeck: 9, minReach: 14 });
lake = sp.pts;
console.log('  ' + sp.info);

const r = v => Math.round(v);
const fl = v => (Number.isInteger(v) ? v.toFixed(1) : String(v)) + 'f';
const pts = a => a.map(p => `{${r(p[0])},${r(p[1])}}`).join(',');
const wrap = (s, n = 100) => {
  const out = [];
  let line = '  ';
  for (const part of s.split(',')) {
    if (line.length + part.length + 1 > n) { out.push(line); line = '  '; }
    line += part + ',';
  }
  out.push(line.replace(/,$/, ''));
  return out.join('\n');
};

// Städte wie im Mockup (Name, lon, lat, Textposition, Anker)
const cities = [
  ['Radolfzell',      8.975, 47.742,  80,  82, 'end'],
  ['Überlingen',      9.160, 47.766, 196,  62, 'start'],
  ['Meersburg',       9.272, 47.693, 262, 128, 'start'],
  ['Konstanz',        9.178, 47.663, 196, 170, 'end'],
  ['Friedrichshafen', 9.475, 47.652, 370, 152, 'middle'],
  ['Romanshorn',      9.378, 47.563, 308, 254, 'end'],
  ['Arbon',           9.430, 47.515, 338, 292, 'end'],
  ['Rorschach',       9.490, 47.480, 378, 326, 'middle'],
  ['Lindau',          9.683, 47.546, 494, 244, 'start'],
  ['Bregenz',         9.745, 47.503, 538, 318, 'end']
];
const ANCHOR = { start: 0, middle: 1, end: 2 };
const ICONS = ['sun', 'cloud', 'partly', 'fog', 'rain', 'snow', 'storm'];

const BS = String.fromCharCode(92);
const QU = String.fromCharCode(34);
const esc = s => s.split(BS).join(BS + BS).split(QU).join(BS + QU);

let o = `// Automatisch erzeugt von tools/extract_geo.js - nicht von Hand ändern.
// Quelle: bodensee-monitor.html (Mockup). Alle Koordinaten sind bereits
// Displaypixel; die Lon/Lat-Projektion ist beim Extrahieren passiert.
#pragma once
#include <cstdint>

namespace bodensee {

struct Pt { int16_t x, y; };

// Uferlinie des Bodensees (OpenStreetMap, vereinfacht)
constexpr Pt LAKE[] = {
${wrap(pts(lake))}
};
constexpr int LAKE_N = ${lake.length};

// Insel Reichenau
constexpr Pt ISLAND[] = {
${wrap(pts(island))}
};
constexpr int ISLAND_N = ${island.length};

`;

// Zonenpolygone: vom Mockup bereits fertig geschnitten
ZONES.forEach((z, i) => {
  o += `constexpr Pt ZONE${i}[] = {\n${wrap(pts(z))}\n};\n`;
  o += `constexpr int ZONE${i}_N = ${z.length};\n\n`;
});

o += `constexpr const Pt *ZONES[3] = {ZONE0, ZONE1, ZONE2};
constexpr int ZONE_N[3] = {ZONE0_N, ZONE1_N, ZONE2_N};

// Grenzlinien der Warnbereiche (für die gestrichelte Trennung)
constexpr Pt ZONE_LINE[2][2] = {
  {{${r(L1[0][0])},${r(L1[0][1])}},{${r(L1[1][0])},${r(L1[1][1])}}},
  {{${r(L2[0][0])},${r(L2[0][1])}},{${r(L2[1][0])},${r(L2[1][1])}}}
};

// Orte: Punkt auf der Karte + Beschriftung (anchor 0=links 1=mittig 2=rechts)
struct City { const char *name; int16_t px, py, tx, ty; uint8_t anchor; };
constexpr City CITIES[] = {
`;
cities.forEach(([n, lo, la, tx, ty, an]) => {
  const p = P(lo, la);
  o += `  {"${esc(n)}", ${r(p[0])}, ${r(p[1])}, ${tx}, ${ty}, ${ANCHOR[an]}},\n`;
});

o += `};
constexpr int CITY_N = ${cities.length};

// Langjährige Monatsmittel des Pegels Konstanz (m)
constexpr float MONTH_MEAN[12] = {${MM.map(fl).join(',')}};

// --- Szenarien (Platzhalterdaten aus dem Mockup) ---
struct Zone { uint8_t status; int16_t dir; uint8_t bft; };
struct Day { const char *name; uint8_t icon; int8_t hi, lo; const char *detail; };
struct Scenario {
  const char *key, *name, *date, *upd;
  int16_t day;
  float pg_off; int16_t pg_c, pg_w;
  float wt[14];
  Zone z[3];
  const char *waves, *foehn, *alpen, *sun;
  Day fc[4];
};

constexpr Scenario SCENARIOS[] = {
`;

for (const [key, s] of Object.entries(SCEN)) {
  const z = s.z.map(v => `{${v.s},${v.dir},${v.bft}}`).join(',');
  const fc = s.fc.map(([d, ic, hi, lo, det]) =>
    `{"${esc(d)}",${ICONS.indexOf(ic)},${hi},${lo},"${esc(det)}"}`).join(',\n     ');
  o += `  {"${key}", "${esc(s.name)}", "${esc(s.date)}", "${s.upd}", ${s.day},
   ${fl(s.pg.off)}, ${s.pg.c}, ${s.pg.w},
   {${s.wt.map(fl).join(',')}},
   {${z}},
   "${esc(s.waves)}", "${esc(s.foehn)}", "${esc(s.alpen)}", "${esc(s.sun)}",
   {${fc}}},
`;
}

o += `};
constexpr int SCENARIO_N = ${Object.keys(SCEN).length};

}  // namespace bodensee
`;

fs.writeFileSync(OUT, o);
console.log(`geschrieben: ${OUT}`);
console.log(`  Ufer ${lake.length}, Insel ${island.length}, ` +
            `Zonen ${ZONES.map(z => z.length).join('/')}, ` +
            `Szenarien ${Object.keys(SCEN).length}`);
