# Klangbild Master

Die komplette Mastering-Kette in einem Plugin – **Pult → Samt → Opto → Bus → Trio → Weite → Limit**, dazu
**Lautheit** (Messung) und **Referenz** (A/B mit Referenzsongs) fest am Ende. Audio Unit für Logic Pro
(außerdem VST3 und Standalone), gebaut mit [JUCE](https://juce.com). Gehört auf den **Stereo Out**.

![Klangbild Master](docs/screenshot.png)

## Bedienung

- **Ansicht RACK / EINZELN:** *RACK* zeigt alle eingeschalteten Module gleichzeitig als flache Streifen in Signal-Reihenfolge –
  mit den wichtigsten Reglern, Programm-Menü und Pegelanzeige (EIN, AUS, Pegelreduktion). Klick auf den Namen öffnet das Modul groß.
- **Leuchtleisten in den Kacheln:** grün = Pegel hinter dem Modul, blau = Pegelreduktion.

![Rack-Ansicht](docs/rack.png)

- **Kacheln oben:** anklicken = darunter erscheint die vollständige Oberfläche des Moduls (wie im Einzel-Plugin),
  Kippschalter = an/aus (knackfrei, ausgeschaltete Module kosten keine Rechenleistung).
- **Umstecken per Ziehen:** Pult, Samt, Opto, Bus, Trio, Weite und Limit lassen sich in jede Reihenfolge ziehen –
  z. B. Trio vor den Opto oder den EQ hinter die Kompressoren. Lautheit und Referenz bleiben am Ende.
- **Samt** (ab Werk aus) glättet schrille Resonanzen, bevor die Kompressoren arbeiten. Ältere Projekte laden unverändert.
- **Kompressor-Übersicht:** eine Leiste zeigt gleichzeitig, wie viel Opto, Bus, Trio (Tiefen/Mitten/Höhen)
  und Limit gerade wegnehmen. Die **Mix**-Regler daneben steuern direkt die Parallelkompression der
  drei Kompressoren – so arbeitet jeder nur ein bisschen, statt einer kräftig.
- **VERGLEICH:** schaltet auf das unbearbeitete Signal – automatisch **gleich laut** wie die Kette und
  laufzeitkorrigiert. So hört man, was das Mastering klanglich bringt, nicht nur, dass es lauter ist.
  Auf der Taste steht, um wie viel dB angeglichen wird.
- **REFERENZ:** schaltet auf den Referenzsong (im Modul REFERENZ laden), dort auch mit Lautheitsabgleich.
- **Ausgang** und VU-Meter für die ganze Kette.

### Master-Presets
| Preset | Kette |
|---|---|
| Neutral – nur messen | nur Limit als Sicherheitsnetz, Lautheit |
| Soul – warm & breit | Pult sanft, Opto leicht und parallel, Bus-Kleber, etwas breiter, Limit Streaming |
| Blues – live & offen | Pult, Bus parallel, Bass mono, Limit transparent |
| Funk – dicht & tight | Opto, Bus, Trio, Bass mono, Limit Streaming |
| Drei Kompressoren – je ein bisschen | Opto, Bus 2:1 und Trio jeweils nur leicht, Limit transparent |
| Streaming −14 LUFS | Pult, Bus, Trio, Bass mono, Limit Streaming, Lautheit-Ziel −14 LUFS |
| Demo – laut | Bus, Trio, Limit „Laut & druckvoll“, Lautheit-Ziel CD/laut |
| Live-Mitschnitt aufhübschen | Pult → Trio (Bass bändigen) → Opto, Bass mono, Limit transparent |
| Schrille Aufnahme zähmen | Pult, Samt (Resonanzen glätten), Bus parallel, Limit Streaming |

Jedes Modul behält außerdem seine eigenen Programme und die Leiste **Meine Presets** (gemeinsam mit den Einzel-Plugins).

**Tipp:** Lautheit ganz am Ende zeigt, ob das Ziel (z. B. −14 LUFS) erreicht ist – lauter machen mit dem
Gain des Limiters, nicht mit dem Ausgang.

## Installation in Logic Pro

Am einfachsten über den [Klangbild-Installer](https://github.com/Guitoli1/KlangbildInstaller):

```bash
curl -fsSL https://raw.githubusercontent.com/Guitoli1/KlangbildInstaller/main/install.sh | bash
```

## Selbst bauen

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
