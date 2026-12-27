# td3mod

Aangepaste sequencer voor de Behringer TD-3-MO, door plieuwski. De code wordt toegevoegd aan de officiële firmware 1.3.7.

> **Nog niet op een echt apparaat getest, alleen in een emulator.** Start de firmware niet op, dan werkt terugzetten via USB niet en heb je een SWD-programmer nodig. De originele TD-3-MO-software 2.0.1 is niet te downloaden: na elke flash kun je alleen terug naar 1.3.7.

## Bediening

Zet MODE op PATTERN WRITE, stop de sequencer en druk op PITCH MODE. De eerste noot begint een nieuw patroon en vervangt het oude.

| Handeling | Resultaat |
|---|---|
| Noot inhouden | Step staat open |
| + DOWN / UP | Octaaf lager / hoger |
| + ACCENT of SLIDE | Aan / uit (accent = velocity 125) |
| + FUNCTION + toets | Cutoff: lage C = 0 (alleen de knop), hoge C = 80 |
| + FUNCTION + DOWN / UP | Cutoff per stapje |
| Noot los, dan FUNCTION + toets | Cutoff van de laatst ingevoerde noot |
| + WRITE/NEXT tikken | Per tik 1/16 langer |
| Noot loslaten | Naar de volgende step |
| TIME MODE lang | Rust |
| TIME MODE 2x kort | Legato: vorige noot 1/16 langer |
| TIME MODE 1x kort | Gewone time mode |
| BACK | Laatste step wissen |
| PITCH MODE | Opslaan en klaar (FUNCTION sluit niet meer af) |
| START | Opslaan en afspelen |

De patroonlengte volgt de invoer, tot 16 steps. De CUTOFF-knop blijft werken; een step zet het filter vanaf de knopstand verder open.

## Installeren

Open **https://plieuw.github.io/td3mod/** in Chrome of Edge op een computer en volg de stappen. De pagina maakt de firmware uit de officiële 1.3.7 en zet hem via USB op het apparaat.

Installeer eerst de gewone 1.3.7 en controleer geluid, knoppen en filter. Een reservekopie met SynthTribe bevat de cutoffwaarden niet. De speelbare proef staat op https://plieuw.github.io/td3mod/proef/.

## Zelf bouwen

Nodig: Python 3, `gcc-arm-none-eabi` en Node 22 voor de tests.

```sh
sh tests/extern.sh
python3 firmware/build.py extern/td3-re/fw/td3_1.3.7_official.syx
node tests/invoer.mjs
node tests/opslag.mjs
python3 tests/installer.py extern/td3-re/fw/td3_1.3.7_official.syx   # nodig: playwright
```

## Indeling

- `firmware/pq137.c`: de nieuwe sequencer. `CUT_MAX` en `VEL_ACC` bovenin zijn het cutoffmaximum en de accentvelocity.
- `firmware/build.py`: bouwt de code en de webinstaller, en legt vast welke plekken in 1.3.7 worden aangepast.
- `tests/`: draait de firmware op een geëmuleerd MO-bord. `vergelijk.mjs` vergelijkt met het origineel.
- `browserproef/`: speelbare proef. Start met `python3 -m http.server` in die map. Deze gebruikt een aangepaste td3-base; de wijzigingen staan in `bron.txt`.

## Met dank aan

[td3-base en td3-re](https://github.com/garyburton) van Gary Burton, de [jamtronix-wiki](https://wiki.jamtronix.com/td-3/) en het onderzoek van [rv0](https://rv0.be) en [303patterns](https://303patterns.com/td3-midi.html).

Licentie: MPL-2.0. Bevat geen firmware van Behringer. Niet verbonden aan Behringer; TD-3 is een merk van Behringer.
