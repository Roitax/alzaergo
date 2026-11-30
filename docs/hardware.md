# Hardware: ESP32 zwischen Bedienfeld und Steuerbox

Der ESP32 wird zwischen das originale Bedienfeld und die Steuerbox gehängt. Er
reicht alles durch, liest die Höhe mit und ersetzt nur dann die Befehle des
Bedienfelds, wenn Home Assistant den Tisch fahren soll. Drückt jemand eine
Taste am Bedienfeld, bricht die Fahrt aus Home Assistant sofort ab.

> **Stand:** Die Schaltung ist aus dem Protokoll im [README](../README.md)
> abgeleitet und noch **nicht an einem echten Tisch getestet**. Bitte zuerst die
> Messungen aus [inbetriebnahme.md](inbetriebnahme.md) machen.

## Einkaufsliste

| Teil | Anzahl | Hinweis |
|---|---|---|
| ESP32 DevKitC V4 (ESP32-WROOM-32) | 1 | ca. 8 €. Der ESP8266 reicht nicht: Es werden zwei vollwertige serielle Schnittstellen gebraucht. |
| RJ45-Breakout-Board (Buchse auf Schraubklemmen oder Stiftleiste) | 1 | Hier wird das Kabel des Bedienfelds eingesteckt. |
| Patchkabel Cat5e/Cat6, 0,25 bis 0,5 m | 1 | Ein Stecker wird abgeschnitten, das Kabelende geht an die Platine, der Stecker in die Steuerbox. |
| Lochrasterplatine 50 × 70 mm | 1 | Passt ins Gehäuse aus `enclosure/`. |
| Buchsenleisten 2,54 mm | 2 × 19 Pins | Damit der ESP32 steckbar bleibt. |
| Schaltlitze, 2 Schrauben M3 × 10 (selbstschneidend), Kabelbinder | | |
| Widerstände 10 kΩ und 20 kΩ | je 1 bis 3 | Nur falls die KEY-Leitung nicht mit dem Pegelwandler funktioniert (siehe unten). |
| TXS0108E Pegelwandler | 1 | Schon vorhanden. |
| NodeMCU V2 (ESP8266) | 1 | Schon vorhanden, nur fürs Mitschneiden. |

## Belegung der RJ45-Buchse an der Steuerbox

| Pin | Funktion | Richtung |
|---|---|---|
| 1 | Daten Box → Bedienfeld (Anzeige, Höhe) | Box sendet |
| 2 | Daten Bedienfeld → Box (Tasten) | Bedienfeld sendet |
| 4 | KEY (HIGH, solange eine Taste gedrückt ist) | Bedienfeld → Box |
| 5 | GND | |
| 8 | +5 V | Box versorgt das Bedienfeld |
| 3, 6, 7 | vom Bedienfeld nicht benutzt | nicht anschließen |

Seriell: 9600 Baud, 8N1. **Vor dem Verdrahten mit dem Multimeter prüfen, dass
zwischen Pin 5 und Pin 8 wirklich 5 V liegen.** Die Adernfarben eines
Patchkabels sind andere als die im README (dort sind es die Farben im
Bedienfeld-Kabel), also nach Pin-Nummer verdrahten, nicht nach Farbe.

## Verdrahtung

„Box-Seite“ ist das abgeschnittene Patchkabel (Stecker in der Steuerbox),
„Panel-Seite“ ist das Breakout-Board (dort steckt das Bedienfeld).

```
Steuerbox                 TXS0108E                ESP32               TXS0108E              Bedienfeld
(Patchkabel)            B-Seite | A-Seite                           A-Seite | B-Seite     (Breakout-Board)

Pin 1  Box TX  ───────────  B1  |  A1  ──────  GPIO16 (RX)
Pin 2  Box RX  ───────────  B2  |  A2  ──────  GPIO17 (TX)
Pin 4  KEY     ───────────  B3  |  A3  ──────  GPIO32 (KEY raus)
                                               GPIO26 (RX)  ──────  A4  |  B4  ───────────  Pin 2  Panel TX
                                               GPIO25 (TX)  ──────  A5  |  B5  ───────────  Pin 1  Panel RX
                                               GPIO33 (KEY rein) ─  A6  |  B6  ───────────  Pin 4  KEY

Pin 5  GND  ──────────────  GND ───────────────  GND  ─────────────────────────────────────  Pin 5  GND
Pin 8  +5V  ──────────────  VB  ───────────────  5V/VIN  ──────────────────────────────────  Pin 8  +5V
                            VA  ───────────────  3V3
                            OE  ───────────────  3V3
```

Wichtig:

- GND und +5 V gehen **direkt durch** von der Box zum Bedienfeld. Die drei
  Signalleitungen (Pin 1, 2, 4) werden **aufgetrennt** und laufen über den ESP32.
- Es wird nur ein TXS0108E gebraucht (6 von 8 Kanälen). In der Zeichnung ist er
  nur der Übersicht halber zweimal gezeichnet.
- Die GPIO-Nummern stehen so in `esphome/alzaergo-desk.yaml` und lassen sich
  dort ändern.

## Offene Punkte, die erst am Tisch geklärt werden können

1. **Signalpegel.** Viele solcher Steuerungen arbeiten intern mit 3,3 V, obwohl
   sie 5 V Versorgung liefern. Wenn die Datenleitungen im Ruhezustand nur 3,3 V
   haben, kann der Pegelwandler komplett entfallen. Messung siehe
   [inbetriebnahme.md](inbetriebnahme.md).
2. **KEY-Leitung und TXS0108E.** Der TXS0108E hat eingebaute Pull-up-Widerstände
   und treibt nur schwach. Für die Datenleitungen ist das unkritisch. Bei KEY
   kann es Probleme geben: Ohne eingestecktes Bedienfeld zieht er die Leitung
   auf HIGH („Taste gedrückt“), und gegen einen Pull-down in der Box kommt er
   eventuell nicht an. Falls KEY nicht sauber funktioniert:
   - KEY rein (Panel Pin 4 → GPIO33): Spannungsteiler statt TXS, 10 kΩ in Reihe,
     20 kΩ nach GND.
   - KEY raus (GPIO32 → Box Pin 4): direkt verbinden, ohne TXS. 3,3 V reichen
     in der Regel als HIGH.
3. **Stromversorgung.** Ob die 5 V der Steuerbox für den ESP32 reichen (WLAN
   braucht kurzzeitig bis ca. 300 mA), ist nicht bekannt. Für die ersten Tests
   den ESP32 per USB versorgen und Pin 8 **nicht** an 5V/VIN des ESP32
   anschließen. Erst wenn alles läuft, auf Versorgung aus der Box umstellen und
   beobachten, ob der ESP32 stabil bleibt. USB und Box-Versorgung nicht
   gleichzeitig benutzen.
4. **Ausfall des ESP32.** Hängt der ESP32 dazwischen und ist ohne Strom oder
   abgestürzt, funktioniert auch das Bedienfeld nicht. Dann den ESP32 neu
   starten oder das Bedienfeld wieder direkt in die Steuerbox stecken.

## Sicherheit

- Der Tisch hat einen Kollisionsschutz, aber er ist kein Ersatz fürs Hinsehen.
  Fahrten aus Automationen nur auslösen, wenn jemand am Platz ist.
- Die Firmware bricht eine Fahrt ab, wenn eine Taste am Bedienfeld gedrückt
  wird, wenn sich die Höhe 4 Sekunden nicht ändert, wenn der Tisch einen Fehler
  anzeigt oder nach spätestens 90 Sekunden.
