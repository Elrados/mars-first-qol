# Mars First QoL

Inoffizielle Komfort-Mod für **Mars First Logistics**: Tacho und echte Lichter zum Anbauen,
ausführliche Einstellungen für alle steuerbaren Teile, Design-Wechsel während der Fahrt, eine Anzeige
für Schwerpunkt und Schub, ein Spiegel-Modus für den Fahrzeug-Editor und ein Schalter für das Tempolimit.

*English version: [README.md](README.md)*

**[Neueste Version herunterladen](https://github.com/Elrados/mars-first-qol/releases/latest)**

> Steht in keiner Verbindung zu Shape Shop, dem Entwickler von Mars First Logistics, und wird von
> ihm nicht unterstützt.

![Tacho an einem Fahrzeug](docs/images/speedometer.jpg)

| Taste | Funktion |
|-------|----------|
| **F1** | Während der Fahrt zu einem anderen gespeicherten Design wechseln |
| **F2** | Schwerpunkt und Schub anzeigen (Fahrt und Editor) |
| **F3** | Spiegel-Modus (Editor) |
| **T** | Tacho an / aus (je Teil änderbar) |
| **L** | Licht an / aus (je Teil änderbar) |

Die Mod richtet sich nach der Sprache des Spiels: Englisch, Deutsch, Französisch, Spanisch,
Italienisch, brasilianisches Portugiesisch, Niederländisch, Russisch, Japanisch, vereinfachtes
Chinesisch und Koreanisch. Alle Übersetzungen stammen von einer KI (Claude) und wurden nicht von
Muttersprachlern gegengelesen. Korrekturen sind willkommen.

## Installation

Getestet nur unter Linux mit Proton, mit der Steam-Version des Spiels, Build v202610030813. Für
Windows ist es dieselbe Datei, **dort wurde die Mod aber noch nicht getestet**. Rückmeldungen sind willkommen.

Vorher bitte die Spielstände sichern. Unter Windows liegen sie in
`%USERPROFILE%\AppData\LocalLow\Shape Shop\Mars First Logistics`.

### Windows

1. Spiel schließen.
2. Zip unter [Releases](https://github.com/Elrados/mars-first-qol/releases/latest) herunterladen und entpacken.
3. In Steam Rechtsklick auf das Spiel → *Verwalten* → *Lokale Dateien durchsuchen*.
4. `version.dll` in diesen Ordner kopieren, neben `Mars First Logistics.exe`.

### Linux (Proton)

1. `version.dll` wie oben in den Spielordner kopieren oder `./install.sh` aus dem entpackten Zip starten.
2. In Steam Rechtsklick auf das Spiel → *Eigenschaften* → *Allgemein* → *Startoptionen* und eintragen:

   ```
   WINEDLLOVERRIDES="version=n,b" %command%
   ```

   Ohne diese Zeile beachtet Proton die Datei nicht.

### Prüfen, aktualisieren, entfernen

- Läuft die Mod, öffnet F1 während der Fahrt die Design-Übersicht, und im Spielordner liegt `MarsFirstQoL.log`.
- **Aktualisieren:** `version.dll` bei geschlossenem Spiel ersetzen.
- **Entfernen:** `version.dll` und `MarsFirstQoL.ini` löschen (oder `./install.sh uninstall`). Originaldateien des Spiels bleiben unverändert.

Ein Mod-Loader ist nicht nötig. Zusammen mit anderen Mods wurde sie nicht getestet.

## Tacho und Lichter

Vier neue Teile, im Inventar unter „Hilfsmittel“ und von Anfang an freigeschaltet:

| Teil | Preis | Gewicht | |
|------|-------|---------|--|
| Tacho | 60 | 0,3 | Zeiger und Ziffern, auch im Dunkeln lesbar |
| Kleiner Scheinwerfer | 90 | 0,3 | kompakt, mittlerer Lichtkegel |
| Großer Scheinwerfer | 240 | 0,8 | schmal und weit |
| Flutlicht | 320 | 1,0 | breit und kurz |

- **Tacho:** Geschwindigkeit, Tempo über Grund oder Steigrate; km/h, mph oder m/s; Skalenende 20–500; Farbe, Neigung, zu Beginn an.
- Ist ein Tacho an, steht das Tempo auch unten links auf dem Bildschirm, im Stil der Treibstoffanzeige. „Auf dem Bildschirm“ in den Einstellungen des Teils schaltet das ab. Bei mehreren Tachos zählt der erste, der an ist.
- **Lichter:** Umschalten, Halten oder nachts automatisch an; Helligkeit, Reichweite, Kegelbreite, Farbe, Neigung.
- Die Tasten lassen sich wie bei jedem anderen Teil unter „Steuerung konfigurieren“ ändern.

![Lichter bei Nacht](docs/images/lights.jpg)

## Einstellungen für alle steuerbaren Teile

Fahrzeug-Editor (V) → „Steuerung konfigurieren“ → Teil anklicken → **Einstellungen**. Unten am
Bildschirm steht eine kurze Erklärung zur gewählten Einstellung.

| Teil | Einstellungen |
|------|---------------|
| Servos, Zylinder | Halten / Umschalten / Schrittweise / Eingabe folgen, Tempo, sanftes Anfahren, analoges Tempo, Grenzen, Ruhelage und Rückstelltempo, Kraft |
| Räder | Motorkraft, Tempolimit, Gasannahme, Zusatzbremse, Tempomat, Lenkwinkel, Lenktempo, Seitenhalt, Federung, Dämpfung, Antrieb/Lenkung umkehren, Magnetverhalten |
| Raketen | Halten / Umschalten, Schub, sanftes Anfahren, analoger Schub |
| RCS | Schub, Nicken, Rollen, Gieren |
| Elektromagnet, Schwerkraftdämpfer | Umschalten / Halten, zu Beginn an |
| Bohrer, Laser, Hupe | Halten / Umschalten |
| Kugelausgabe | Abstand, einzeln pro Tastendruck |
| Greifhaken | Windentempo |
| Relais, Und, Nicht, Sensor, Schalter | Normal / Umschalten / Einzelimpuls / Blinken, Verzögerungen |

- **Für alle gleichen** kopiert die Werte auf alle Teile derselben Gruppe, zum Beispiel alle Räder.
- **Zurücksetzen** stellt das Originalverhalten wieder her.
- Rückgängig, Kopieren, Fahrzeug-Slots und Spielstände übernehmen die Werte.

![Einstellungen eines Rads](docs/images/settings.jpg)

## Tempolimit

Hauptmenü → „Einstellungen“ → „Spiel“ → **Tempolimit für Fahrzeuge**. Das Spiel bremst Fahrzeuge am
Boden auf 162 km/h (manche Räder erlauben mehr) und in der Luft auf 540 km/h. Ohne Häkchen entfallen
beide Grenzen; es bleibt nur eine Sicherheitsgrenze von 3600 km/h. Das Limit ist von Haus aus an,
gilt für alle Spielstände und steht in `MarsFirstQoL.ini` im Spielordner. Die Höhengrenze des Spiels bleibt.

## Design wechseln während der Fahrt (F1)

Auswahl mit Maus, Pfeiltasten oder Gamepad; die Tasten 1–9 laden den Slot mit dieser Nummer. Das neue
Fahrzeug erscheint an der Stelle des alten. Fehlen Teile, wird der Preis angezeigt, und gekauft wird
erst nach einer Bestätigung. Im Editor öffnet F1 weiterhin das Handbuch.

![Design-Übersicht](docs/images/switcher.jpg)

## Schwerpunkt und Schub (F2)

| Zeichen | Bedeutung |
|---------|-----------|
| Schwarz-weiß geviertelter Kreis | Schwerpunkt, beim Fahren einschließlich Ladung und Treibstoff |
| Kleiner weißer Ring | Schwerpunkt ohne Ladung |
| Orange Pfeile | Raketen: Position, Richtung und Stärke (grau: aus, während andere brennen) |
| Oranger Ring auf gestrichelter Linie | Mittelpunkt und Achse des gesamten Schubs |
| Linie vom Schwerpunkt zur Achse | Abstand: grün bis 0,03, gelb bis 0,1, darüber rot. Je länger, desto stärker dreht der Schub das Fahrzeug |

Die Tafel oben rechts nennt die Masse, die Masse, die der Schub tragen kann, und die Lage des
Schwerpunkts neben der Schubachse. 1,00 ist die Breite eines Verbinders.

![Schwerpunktanzeige](docs/images/balance.jpg)

## Spiegel-Modus (F3)

Links/rechts, Vorn/hinten und Oben/unten lassen sich einzeln einschalten und kombinieren. Der Regler
verschiebt eine Ebene aus der Mitte der CPU.

- Anbauen, Einfügen, Entfernen, Lackieren, Tasten, Kanäle und alle Einstellungen werden auf der anderen Seite wiederholt. Rückgängig nimmt beide Seiten zusammen zurück.
- Servos bekommen vertauschte Tasten und Winkel, wenn sie sich sonst nicht spiegelbildlich bewegen würden.
- Gespiegelt wird nur, was sich ab dem Einschalten ändert. Vorhandene Teile bleiben, wie sie sind.
- Fehlen Teile oder ist kein Platz, wird das Original trotzdem gebaut und die Anzeige weist darauf hin. Blockierte Teile werden später erneut versucht.

![Spiegel-Modus](docs/images/mirror.jpg)

## Bekannte Grenzen

- **Ohne die Mod** lassen sich Spielstände und Fahrzeuge weiter laden. Die neuen Teile sind dann
  Hupen, und die Einstellungen werden ignoriert. Speichert man ohne Mod neu, sind sie endgültig weg.
- **Mehrspieler ist nicht getestet.** Einstellungen werden nicht an Mitspieler übertragen; Mitspieler ohne Mod sehen statt der neuen Teile vermutlich Hupen.
- Licht geht durch Wände und wirft keine Schatten.
- Nach einem Spiel-Update sucht die Mod alles Nötige neu. Fehlt etwas, schaltet sie sich ab und schreibt den Grund in `MarsFirstQoL.log`.

## Problem melden

Bitte ein [Issue](https://github.com/Elrados/mars-first-qol/issues) mit Spielversion (unten rechts im
Hauptmenü), System und Inhalt von `MarsFirstQoL.log` anlegen.

## Bauen

Benötigt MinGW-w64 und `make`, zum Beispiel `sudo apt install g++-mingw-w64-x86-64 make`.

- `./build.sh` erzeugt `build/version.dll`
- `./build.sh debug` baut zusätzlich einen Testserver auf 127.0.0.1 ein (nur zum Entwickeln)
- `./package.sh` erzeugt das Zip für die Veröffentlichung in `dist/`

Die Übersetzungen liegen in `src/lang/`; fehlt eine Zeile, erscheint Englisch. `python3 src/lang/check.py`
findet unvollständige Dateien. Die Modelle der neuen Teile liegen in `models/`.

Die Mod wurde mit Hilfe von Claude (Anthropic) entwickelt.

## Lizenz

[MIT](LICENSE). Sie gilt für den Code und die Modelle der Mod. Die Bilder zeigen Inhalte des Spiels,
die dessen Entwickler gehören. Die Mod enthält keine Spieldateien.
