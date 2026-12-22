# HANDOFF - PAPAGEI

## Stand (22.12.2026)
- Vorbild: PPG 1002 Mk2 (Kurzhandbuch und Frontfoto lagen vor). Mono, kein MPE. Kein "PPG", keine "1002" im Namen, auch keine Kurzform
  "PPG" auf dem Icon.
- Engine (dsp/): Bausteine aus AR5CH/PROBLEM 6 (Voice.h, Dsp.h), Verschaltung neu (Engine.cpp): alle Quellenschalter laufen in
  Audiorate. Sync nach dem Handbuch: der Audio/Sub-Oszillator folgt dem Audio-Oszillator. Tests: tests/engine_tests.cpp.
- Eigenes gegenueber dem Original: Mod-Osc-Sync, Echo, Hall, HOLD, LEGATO, VCM, FINISH. OUTPUT II ist kein zweiter Ausgang, sondern
  ein angezerrter Weg am Filter vorbei, der mit der Taste oeffnet.
- GUI (src/PluginEditor.cpp, src/ui/Parts.cpp, src/ui/Toggle.cpp aus HERRIN): zwoelf Module, 1520 x 730, Anordnung wie das Original,
  dunkelgruen, eloxierte Kappen, Leuchtfarbe Orange-Rot.
- Tooltips und Manual: docs/manual-entry.py (Werkzeuge: tools/manuals der Homepage).

## Offen
- Rueckmeldung zu Klang und Optik, danach Endpruefung (swtdr34mz-plugin-pruefer), Homepage-Karte, Manual-Seite, Release 1.0 ([major]).
- Nicht geprueft: in einer echten DAW, Vergleich mit einem echten Geraet. Hub der Regler (Hz, Sekunden, Tiefen) ist geschaetzt,
  das Handbuch nennt keine Zahlen.

## Werkzeuge
- Bild: [PAPAGEI_PLAY=1] PapageiShot out.png 1.5 3
- Standardtest: PAPAGEI_STANDARDTEST=1 PapageiShot (braucht einen Fenstermanager, z. B. openbox in xvfb)
