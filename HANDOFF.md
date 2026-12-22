# HANDOFF - PAPAGEI

## Stand (22.12.2026)
- Vorbild: PPG 1002 Mk2 (Kurzhandbuch und Frontfoto lagen vor). Mono, kein MPE. Kein "PPG", keine "1002" im Namen, auch keine Kurzform
  "PPG" auf dem Icon.
- Engine (dsp/): Verschaltung in Engine.cpp, Oszillatoren in Voice.h (aus AR5CH/PROBLEM 6). Sync nach dem Handbuch: der Audio/Sub-Oszillator
  folgt dem Audio-Oszillator.
- Klang, zweiter Anlauf (22.12.2026): Circuit.h loest die Gleichung der Transistor-Kaskade (Quellen: AMSynths zu PPG 1020/303: Kaskade nach
  Minimoog-Art, drei CA3086, Quellen ohne Puffer direkt ins Filter, Resonanz kostet Pegel). Filter und VCA laufen vierfach (ab 88,2 kHz zweifach, ab 176,4 einfach), Paare leicht
  ungleich (gerade Obertoene), Koppelkondensatoren, Drift/Flattern/Oktavfehler am VCM-Regler, beide VCOs beeinflussen sich ueber die
  Versorgung. Test 3b haelt das Filter gegen die exakte Loesung (unter -45 dB Abweichung). Bauteilwerte des Originals sind nicht bekannt:
  Aussteuerung, Rueckkopplungs-Kondensator und Streuung sind gesetzt, nicht gemessen.
- Eigenes gegenueber dem Original: Mod-Osc-Sync, Echo, Hall, HOLD, LEGATO, VCM, FINISH. OUTPUT II ist kein zweiter Ausgang, sondern
  ein angezerrter Weg am Filter vorbei, der mit der Taste oeffnet.
- GUI (src/PluginEditor.cpp, src/ui/Parts.cpp, src/ui/Toggle.cpp: Kippschalter als 3D-Modell vorgerechnet, tools/toggle/make.py -> res/toggle.png): zwoelf Module, 1520 x 730, Anordnung wie das Original,
  schwarz mit Alu-Seiten, Silberkappen (Schalter dunkler), Schrift Chakra Petch, ein Ara aus gefaltetem Stahl als Emblem
  (Parts.cpp headSteel/headLight): Auge und Fugen leuchten mit dem VCA. Alles leuchtet immer in derselben Farbe (parts::GLOW), die in 18 s von Mint
  ueber Magenta und Bernstein zurueck wandert (parts::glowAt, gestellt in Panel::timerCallback).
- Tooltips und Manual: docs/manual-entry.py (Werkzeuge: tools/manuals der Homepage).

## Offen
- Klang, Optik und Farbwechsel sind freigegeben, Endpruefung und Reglerpruefung (tests/knob_tests.cpp) erledigt. 1.0 freigegeben am 22.12.2026.
- Nicht geprueft: in einer echten DAW, Vergleich mit einem echten Geraet. Hub der Regler (Hz, Sekunden, Tiefen) ist geschaetzt,
  das Handbuch nennt keine Zahlen.

## Werkzeuge
- Bild: [PAPAGEI_PLAY=1] PapageiShot out.png 1.5 3
- Standardtest: PAPAGEI_STANDARDTEST=1 PapageiShot (braucht einen Fenstermanager, z. B. openbox in xvfb)
- Reglerpruefung: build-tests/knob_tests (-v zeigt alle Werte, -v "echo, hall" nur diese Szene): jeder Regler im laufenden Ton gedreht,
  gerissen, geruettelt; Filter, Resonanz, Presetwechsel, Tonwiederholung. Gemeinsamer Bedientest: -DSWTD_STANDARD=ON, build/StandardTest
