# Gehäuse

![Vorschau](preview_assembly.png)

Zweiteiliges Gehäuse (Boden und Deckel) für die Lochrasterplatine 50 × 70 mm mit
ESP32 und Pegelwandler sowie das RJ45-Breakout-Board. Außenmaße ca.
115 × 55 × 28 mm.

- `alzaergo_case.scad`: parametrisches OpenSCAD-Modell
- `alzaergo_case_base.stl`, `alzaergo_case_lid.stl`: fertig exportiert mit den Standardmaßen

Öffnungen: Micro-USB des ESP32 (Stirnseite), RJ45-Buchse fürs Bedienfeld und
eine Kerbe fürs Patchkabel zur Steuerbox (andere Stirnseite, mit zwei Schlitzen
im Boden für einen Kabelbinder als Zugentlastung). Zwei Laschen zum Anschrauben
unter der Tischplatte. Der Deckel wird mit zwei M3-Schrauben gehalten und drückt
die Platine mit zwei Stiften nach unten.

**Vor dem Drucken nachmessen.** RJ45-Breakout-Boards sind je nach Händler
verschieden groß. Diese Werte oben in der `.scad`-Datei anpassen:

| Parameter | Bedeutung | Standard |
|---|---|---|
| `bay_l` | Platz fürs RJ45-Board in Längsrichtung | 38 mm |
| `rj45_w`, `rj45_h` | Öffnung für die Buchse | 16,6 × 14,2 mm |
| `rj45_y`, `rj45_z` | Lage der Buchse (Mitte seitlich, Unterkante über Boden) | 16 mm, 2 mm |
| `usb_y`, `usb_z` | Lage der USB-Buchse (seitlich, Höhe über der Platine) | 25 mm, 11,5 mm |
| `stack_h` | Bauhöhe über der Lochrasterplatine | 18 mm |
| `cable_d` | Durchmesser des Patchkabels | 6,5 mm |

Das RJ45-Board hat im Gehäuse keine eigenen Befestigungspunkte (die Lochbilder
sind zu unterschiedlich). Es wird von der Wandöffnung geführt und mit
doppelseitigem Klebeband oder Heißkleber fixiert.

Druck: PLA oder PETG, 0,2 mm Schichthöhe, ohne Stützen. Der Boden wird wie
exportiert gedruckt, der Deckel liegt mit der Außenseite auf dem Druckbett.

Das Gehäuse ist bisher nur konstruiert, nicht probegedruckt.
