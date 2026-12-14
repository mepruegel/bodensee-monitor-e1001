# Bodensee-Monitor für reTerminal E1001

Seeed reTerminal E1001 (ESP32-S3) mit 7,5″ E-Paper, 800 × 480, reines Schwarz/Weiß.
Zeigt eine Bodensee-Übersicht: Seekarte mit drei Sturmwarn-Bereichen, Pegel Konstanz,
Wassertemperatur, 4-Tage-Vorhersage.

**Alles wird auf dem Gerät gezeichnet.** Es gibt keinen Render-Server und keine
Abhängigkeit von einem laufenden PC — nur WLAN für die Web-UI und OTA.

## Dateien

| Datei | Inhalt | wer ändert |
|---|---|---|
| `esphome/bodensee-monitor.yaml` | **das Paket** — Schriften, Display, Web-UI, Tasten, Schnittstelle | Paket |
| `esphome/trmnl03.yaml` | Beispiel-Gerätedatei: Name, WLAN, Secrets | du |
| `esphome/bodensee_geo.h` | **generiert** — Uferlinie, Zonen, Orte, Szenarien | Paket |
| `esphome/bodensee_draw.h` | Muster, Polygonfüllung, Symbole, Wetter-Icons, Pegel-Rechnung | Paket |
| `esphome/bodensee_layout.h` | Kopfzeile, Karte, Vorhersage, rechte Spalte | Paket |
| `esphome/bodensee_data.h` | Parser für die Werte aus Home Assistant | Paket |
| `homeassistant/packages/bodensee_monitor.yaml` | Helfer, Pegelonline-Sensor, Template-Sensoren | Paket |
| `homeassistant/blueprints/automation/bodensee_monitor.yaml` | Automation, die die Werte schickt | Paket |
| `tools/extract_geo.js` | erzeugt `bodensee_geo.h` aus dem Mockup | — |
| `tools/sim/` | Zeichenlogik am PC testen, ohne zu flashen | — |

Installiert wird aus `esphome/`. (Lokal liegt daneben noch die ungeteilte
Arbeitskopie `esphome-reterminal-e1001-trmnl03.yaml`; sie ist bewusst nicht im
Repository, weil sie Zugangsdaten im Klartext enthält.)

## Installation

Voraussetzung: **Home Assistant** (das Gerät zeichnet nur, gerechnet wird in HA)
und **ESPHome**.

**1. HA-Paket einbinden.** `homeassistant/packages/bodensee_monitor.yaml` nach
`<config>/packages/` kopieren. Fehlt die Zeile in `configuration.yaml`, ergänzen:

```yaml
homeassistant:
  packages: !include_dir_named packages
```

An der Paketdatei ist **nichts einzustellen** — außer du nennst dein Gerät
anders als `trmnl03`, dann ersetze diesen Namen darin. Danach HA neu starten.

**2. Gerät anlegen.** `esphome/trmnl03.yaml` als Vorlage nehmen, `device_name`
setzen und in ESPHome ablegen. Die Datei bindet das Paket ein — entweder lokal
per `!include` oder direkt aus GitHub:

```yaml
packages:
  bodensee:
    url: https://github.com/mepruegel/bodensee-monitor-e1001
    ref: v1
    files: [esphome/bodensee-monitor.yaml]
```

**3. Secrets.** Gebraucht werden `wifi_ssid`, `wifi_password`,
`api_encryption_key`, `trmnl03_ap_password` und `trmnl03__ota_password` (die
letzten beiden nach `device_name` benennen, wenn das Gerät anders heißt; der
doppelte Unterstrich beim OTA-Passwort ist ESPHomes eigene Schreibweise und
kein Tippfehler). Einen
API-Schlüssel erzeugt ESPHome unter *Edit* → *Secrets*, oder:

```bash
python -c "import os,base64; print(base64.b64encode(os.urandom(32)).decode())"
```

**4. Aufspielen.** `esphome run trmnl03.yaml`. Beim ersten Mal per USB, danach
per OTA.

**5. Blueprint importieren.** In HA unter *Einstellungen* → *Automationen* →
*Blueprints* → *Blueprint importieren* diese URL einfügen:

```
https://github.com/mepruegel/bodensee-monitor-e1001/blob/main/homeassistant/blueprints/automation/bodensee_monitor.yaml
```

Alternativ die Datei nach `<config>/blueprints/automation/bodensee/` kopieren.
Dann in HA eine Automation daraus anlegen. Auszufüllen sind:

| Feld | Was |
|---|---|
| **ESPHome-Gerätename** | derselbe wie in Schritt 2 — daraus bildet der Blueprint `esphome.<name>_set_conditions` und `…_set_forecast` |
| **Wetter-Entität** | deine `weather.*`-Entität; die einzige Stelle, an der sie steht |
| Sturmwarnung | die drei Sensoren West, Mitte, Ost **in dieser Reihenfolge** (optional) |
| Wassertemperatur | eigener Sensor, falls vorhanden (optional) |
| Pegel, Trend, Takt | vorbelegt, normalerweise unverändert lassen |

Zum Schluss die Automation einmal von Hand auslösen.

### Datenquellen

| Wert | Quelle | automatisch? |
|---|---|---|
| Pegel Konstanz | Pegelonline (WSV), alle 15 Min, ohne Schlüssel | ja |
| Trend 24 h | dieselbe API | ja |
| Monatsmittel | fest im Gerät (`MONTH_MEAN[12]`) | ja |
| Wetter + 4 Tage | deine HA-`weather`-Entität | ja |
| Sonnenauf-/untergang | HA `sun.sun` | ja |
| Sturmwarnung West/Mitte/Ost | [Lake Constance Storm Checker](https://github.com/mepruegel/hacs_lakeConstanceStormWarnings) (HACS) | ja, falls installiert |
| …ersatzweise | drei `input_select` von Hand | **nein** |
| **Wellenhöhe, Föhn, Alpensicht** | — | **nein**, drei `input_text` |
| Wassertemperatur | eigener HA-Sensor, falls vorhanden | optional |

**Sturmwarnung:** Der DWD veröffentlicht Warnungen nur für Landkreise, nicht für
die Seebereiche; der amtliche Sturmwarndienst nur als HTML. Die HACS-Integration
[Lake Constance Storm Checker](https://github.com/mepruegel/hacs_lakeConstanceStormWarnings)
schließt diese Lücke und liefert West, Mitte und Ost als Sensoren — beim
Blueprint-Import wählst du sie einfach aus. Ohne sie setzt du die drei
`input_select` von Hand; liefert ein Sensor keinen verwertbaren Zustand, greift
ebenfalls der Helfer.

**Was manuell bleibt:** Wellenhöhe, Föhn und Alpensicht — dafür gibt es keine
freie Quelle, das sind Eingabefelder in HA.

Kommt nichts an, behält das Gerät die zuletzt gesendeten Werte. Wurde noch nie
etwas geschickt, zeigt es die Mock-Szenarien — es ist also auch ohne HA testbar.

**Mit Deep Sleep gilt das nur bis zum nächsten Aufwachen:** der Zustand liegt im
normalen RAM und geht beim Schlafen verloren, das Gerät zeigt danach zunächst
wieder Szenario-Werte, bis die Automation das nächste Mal sendet. Wer das nicht
will, lässt Deep Sleep aus (Netzbetrieb) oder taktet die Automation enger.

## Design ändern

Die Geometrie stammt aus dem HTML-Mockup (`bodensee-monitor.html`). Nach einer
Änderung dort neu erzeugen:

```bash
node tools/extract_geo.js <pfad>/bodensee-monitor.html esphome/bodensee_geo.h
```

Das Skript führt die Mockup-Skripte wirklich aus, damit Kartenprojektion und
Zonenschnitt exakt dieselben Zahlen ergeben wie im Browser.

**Eine Abweichung vom Mockup ist Absicht:** Die Landzunge im Rheindelta vor
Bregenz wird entfernt und durch die vereinfachte Uferlinie ersetzt — sie steht
nicht auf jeder Karte und sieht im 1-Bit-Raster wie ein Zeichenfehler aus. Das
Skript erkennt sie an der Form (weiter Auslauf durch einen schmalen Hals), nicht
an festen Indizes, und meldet sie beim Lauf. Breitere Halbinseln wie Lindau
bleiben erhalten.

## Schriftwahl

**Inter**, nicht Roboto. Ein Vergleich von Roboto Condensed, Inter, IBM Plex
Sans und Jost — gerendert im selben Monochrom-Modus, den ESPHome benutzt
(FreeType `FT_LOAD_TARGET_MONO`, kein Anti-Aliasing) — war bei 9–11 px
eindeutig: Inter hält die Stämme am saubersten, IBM Plex war knapp dahinter,
Roboto Condensed brach bei 9 px zusammen. Inter ist zugleich die Schrift des
Mockups.

Kleinste Größen stehen auf 11 px; darunter wird es auf E-Paper unsauber,
egal welche Schrift. Bitmap-Fonts (`.bdf`/`.pcf`) kann ESPHome zwar laden, sie
gelten aber nur für genau eine Größe — bei zehn verschiedenen Größen im Layout
unpraktisch.

## Vor dem Flashen am PC prüfen

Spart Flash-Zyklen: Die Zeichenlogik läuft gegen einen Nachbau der ESPHome-API
und schreibt Bilder aller Szenarien.

```bash
# Bilder erzeugen (tools/sim/out/*.png)
docker run --rm -v "$PWD:/src" -w /src gcc:13 \
  bash -c "g++ -std=c++17 -I. -Itools/sim -O1 tools/sim/main.cpp -o /tmp/s && /tmp/s /src/tools/sim/out"

# prüfen, ob Texte aus ihrem Bereich laufen (deutsche Wörter sind lang)
docker run --rm -v "$PWD:/src" -w /src gcc:13 \
  bash -c "g++ -std=c++17 -I. -Itools/sim -O1 tools/sim/bounds.cpp -o /tmp/b && /tmp/b"
```

Im Simulator sind Texte nur Platzhalterbalken — er prüft Geometrie, Position und
Breite, nicht die Glyphen.

## Bauen und aufspielen

```bash
cd esphome
esphome compile trmnl03.yaml
esphome upload  trmnl03.yaml --device trmnl03.local
esphome logs    trmnl03.yaml --device trmnl03.local
```

## Bedienung

**Web-UI:** `http://trmnl03.local` — Szenario wählen, Einzelwerte setzen,
invertieren, Tastenbelegung ändern. Jede Änderung zeichnet sofort neu.

Unter *Anzeige* gibt es zusätzlich **Temperatur auf Karte**: blendet die
Wassertemperatur mitten im See aus. Der Wert steht ohnehin in der rechten
Spalte, auf der Karte ist er also optional.

**Per REST steuern** (z. B. zum Durchtesten). Der Pfad ist der *Anzeigename*,
URL-kodiert — nicht die ESPHome-ID. POST braucht `Content-Length: 0`:

```bash
curl -X POST -H "Content-Length: 0" \
  "http://trmnl03.local/select/Szenario/set?option=Hochwasser%20im%20Juni"
curl -X POST -H "Content-Length: 0" "http://trmnl03.local/switch/Invertiert/toggle"
curl "http://trmnl03.local/number/Pegel"
```

Nach jeder Änderung zeichnet das E-Paper neu und braucht dafür **gut 8 Sekunden**.
Liest man den Status sofort danach, steht dort noch der alte Wert — kein Fehler.

**Tasten:**

| Taste | Funktion |
|---|---|
| 1 | frei belegbar (Web-UI), Standard: Neu zeichnen |
| 2 | **fest:** zwischen positiver und negativer Anzeige wechseln |
| 3 | frei belegbar (Web-UI), Standard: Szenario weiter |

Zur Auswahl stehen: Neu zeichnen, Szenario weiter, Szenario zurück, Invertieren, Keine.

## Deep Sleep

Gesteuert über den HA-Helfer `input_boolean.<device_name>_deep_sleep`, die
Schlafdauer über `input_number.<device_name>_schlafdauer`. Beide legt das
HA-Paket an. **Zum Testen ausschalten** — sonst ist die Web-UI nur in den
Sekunden nach dem Aufwachen erreichbar.

## Stand und Grenzen

- **Echte Daten für Pegel, Wetter und Sturmwarnung** kommen aus Home Assistant;
  Wellenhöhe, Föhn und Alpensicht bleiben Eingabefelder (siehe Datenquellen).
  Die sieben Mock-Szenarien bleiben als Prüfstand erhalten.
- **Kein öffentliches Repository.** Für `remote_package` aus GitHub muss das
  Projekt erst dorthin gepusht werden; bis dahin bindet die Gerätedatei das Paket
  lokal per `!include` ein.
- **Nicht pixelgleich zum Mockup.** Schraffuren werden gerastert nachgebaut, und
  E-Paper kennt kein Anti-Aliasing. Layout, Positionen und Texte stimmen überein.

## Lizenz

MIT — siehe [LICENSE](LICENSE).
