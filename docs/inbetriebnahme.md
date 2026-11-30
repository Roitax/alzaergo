# Inbetriebnahme Schritt für Schritt

## 1. Messen (Multimeter, 5 Minuten)

Bedienfeld über Breakout-Board und Patchkabel 1:1 durchverbinden (alle fünf
Adern Pin 1, 2, 4, 5, 8 gerade durch), Tisch einschalten, dann gegen GND (Pin 5)
messen:

| Messung | Erwartung | Dein Wert |
|---|---|---|
| Pin 8 | ca. 5 V | |
| Pin 1 im Ruhezustand | 5 V oder 3,3 V | |
| Pin 2 im Ruhezustand | 5 V oder 3,3 V | |
| Pin 4, keine Taste gedrückt | ca. 0 V | |
| Pin 4, Taste „hoch“ gehalten | 5 V oder 3,3 V | |

Haben Pin 1, 2 und 4 höchstens 3,3 V, ist kein Pegelwandler nötig.

## 2. Mitschneiden mit dem NodeMCU (ESP8266)

Der Mitschneider hört nur zu und sendet nichts. Der Tisch funktioniert dabei
ganz normal weiter. Der NodeMCU wird per USB versorgt.

Verdrahtung (zusätzlich zur 1:1-Verbindung aus Schritt 1 werden drei Leitungen
angezapft):

| Tisch | TXS0108E | NodeMCU |
|---|---|---|
| Pin 1 (Box sendet) | B1 → A1 | D5 |
| Pin 2 (Bedienfeld sendet) | B2 → A2 | D6 |
| Pin 4 (KEY) | B3 → A3 | D7 |
| Pin 5 (GND) | GND | GND |
| | VB | VU / VIN (5 V vom USB) |
| | VA und OE | 3V3 |

Pin 8 (+5 V vom Tisch) wird **nicht** mit dem NodeMCU verbunden.

Flashen und Log ansehen:

```
cd esphome
cp secrets.yaml.example secrets.yaml      # WLAN-Daten eintragen
esphome run sniffer-esp8266.yaml
```

Dann bitte diese Abläufe durchspielen und das Log speichern:

1. 20 Sekunden nichts tun.
2. „Hoch“ 2 Sekunden halten, dann „runter“ 2 Sekunden.
3. Speicher 1, 2 und 3 je einmal drücken und fahren lassen. Einmal während der
   Fahrt eine Taste drücken (stoppt der Tisch?).
4. 70 Sekunden warten, bis `---` erscheint (Sperre). Dann „hoch“ drücken, danach
   M 3 Sekunden halten zum Entsperren.
5. Wenn du Zeit hast: 20 Minuten liegen lassen, bis die Anzeige ganz aus ist,
   dann eine Taste drücken.

Mit dem Log lässt sich prüfen, ob die Firmware die Sperre, das Aufwecken und
das Stoppen einer Speicherfahrt richtig behandelt. Diese drei Punkte sind im
Code bisher nur nach Handbuch und README umgesetzt.

## 3. ESP32 einbauen

Verdrahtung nach [hardware.md](hardware.md). Für den ersten Test den ESP32 per
USB versorgen.

```
cd esphome
esphome run alzaergo-desk.yaml
```

Prüfen, in dieser Reihenfolge:

1. Bedienfeld funktioniert wie vorher (hoch, runter, Speicher, Anzeige).
2. In Home Assistant erscheint das Gerät „Schreibtisch“ (Einstellungen → Geräte,
   ESPHome wird automatisch gefunden). Die Höhe stimmt mit der Anzeige überein.
3. „Zielhöhe“ auf einen Wert 5 cm über der aktuellen Höhe setzen. Der Tisch
   fährt und hält an. **Hand an der Bedienfeld-Taste lassen:** Jede Taste bricht
   die Fahrt ab.
4. Speicher 1 bis 3 und „Stopp“ testen.
5. Sperre testen: 70 Sekunden warten, dann aus Home Assistant fahren. Die
   Firmware hält dafür zuerst M gedrückt, bis `---` verschwindet.

Tipp: Mit Einstellung **S-7 = 0** (M und T 5 Sekunden halten, siehe Handbuch)
lässt sich die automatische Sperre des Tischs abschalten. Dann entfällt das
Entsperren ganz.

## 4. Home Assistant

- Dashboard-Karte: [`homeassistant/dashboard-card.yaml`](../homeassistant/dashboard-card.yaml)
- Steh-Erinnerung: [`homeassistant/automation-steh-erinnerung.yaml`](../homeassistant/automation-steh-erinnerung.yaml)

Entitäten des Geräts:

| Entität | Funktion |
|---|---|
| `cover.schreibtisch_tisch` | Hoch (fährt ganz nach oben), runter, Stopp, Position in Prozent |
| `sensor.schreibtisch_hohe` | Höhe in cm |
| `number.schreibtisch_zielhohe` | „Fahre auf X cm“ |
| `button.schreibtisch_speicher_1` bis `_3` | Speichertasten des Tischs |
| `button.schreibtisch_stopp` | Fahrt abbrechen |
| `sensor.schreibtisch_anzeige` | Was das Display zeigt (z. B. `76.5`, `---`, `E05`) |
| `sensor.schreibtisch_letzte_aktion` | Ergebnis der letzten Fahrt aus Home Assistant |

Die Höhe ist nach einem Neustart des ESP32 erst bekannt, wenn der Tisch einmal
seine Anzeige gesendet hat. Zeigt „Letzte Aktion“ `height unknown`, einmal eine
Taste am Bedienfeld drücken.
