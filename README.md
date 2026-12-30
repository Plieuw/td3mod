# td3mod

Aangepaste sequencer voor de Behringer TD-3-MO, door plieuwski. De code wordt toegevoegd aan de officiële firmware 1.3.7.

> **Getest op één echte TD-3-MO en in een emulator. Flashen blijft op eigen risico.** Start de firmware niet op, dan werkt terugzetten via USB niet en heb je een SWD-programmer nodig. De originele TD-3-MO-software 2.0.1 is niet te downloaden: na elke flash kun je alleen terug naar 1.3.7.

## Bediening

Zet MODE op PATTERN WRITE, stop de sequencer en druk op PITCH MODE. De eerste noot begint een nieuw patroon en vervangt het oude.

| Handeling | Resultaat |
|---|---|
| Noot inhouden | Step staat open |
| + DOWN / UP tikken | Octaaf lager / hoger |
| + ACCENT of SLIDE tikken | Aan / uit bij het loslaten (accent = velocity 125) |
| + ACCENT of SLIDE vasthouden + toets | Punch, zie hieronder |
| + FUNCTION + toets | Cutoff: lage C = 0 (alleen de knop), hoge C = 80 |
| + FUNCTION + DOWN / UP | Cutoff per stapje |
| + UP (0) vasthouden + toets | Subdivision: de noot herhaalt binnen de step |
| + DOWN vasthouden + toets | Klokeffect, zie hieronder |
| + DOWN en UP samen | Vibrato aan / uit, één golf per step |
| + FUNCTION + SLIDE | Cutoffbeweging: geen, slide, open, dicht |
| + FUNCTION + ACCENT | Tikken: volgende LFO-snelheid van deze noot |
| + FUNCTION + ACCENT vasthouden + toets | LFO-snelheid van deze noot, C = uit |
| + FUNCTION + TIME MODE vasthouden + toets | LFO-diepte van deze noot, C = klein t/m hoge C = vol (tikken: 4, 7, 10, 13 van de 13) |
| Noot los, dan UP + toets | Subdivision van de laatst ingevoerde noot |
| Noot los, dan FUNCTION + toets | Cutoff van de laatst ingevoerde noot |
| + TIME MODE of WRITE/NEXT tikken | Tie: per tik 1/16 langer |
| Noot loslaten | Naar de volgende step |
| TIME MODE kort, zonder noot | Rust |
| WRITE/NEXT, zonder noot | Kopieer de laatst ingevoerde noot inclusief alle step-FX naar de volgende step |
| TIME MODE lang, zonder noot | Slide op de laatst ingevoerde noot aan / uit |
| BACK | Laatste step wissen |
| PITCH MODE | Opslaan en klaar (FUNCTION sluit niet meer af) |
| START | Opslaan en afspelen |

Met WRITE/NEXT kopieer je na het loslaten een noot naar één nieuwe step: toonhoogte, octaaf, accent, slide, cutoff, subdivision, klokeffect, beweging, vibrato, LFO en punch gaan mee. De kopie krijgt een eigen aanslag en is direct bewerkbaar met de bestaande FX-combinaties; de oorspronkelijke noot verandert niet. Ties worden niet automatisch vermenigvuldigd. Is nog geen noot ingevoerd, dan blijft de bestaande bediening gelden.

Elke invoer laat de noot horen. Na het loslaten klinkt hij uit op het huidige tempo, zo lang als in het patroon; een rust is stil. BACK laat de noot horen waar je dan op uitkomt.

Tijdens PLAY licht op het toetsenbord de werkelijk gespeelde sequencernoot op. Ties houden de noot-LED vast, rusten maken het toetsenbord donker. Zolang UP of DOWN voor live-FX wordt ingedrukt, toont het toetsenbord de FX-keuze; na loslaten volgt het weer de sequencernoot. FUNCTION en STOP geven de gewone toetsverlichting terug. De noot-LED volgt de discrete toonhoogte, niet de snelle pitch- of ringmodulatie.

De patroonlengte volgt de invoer, tot 16 steps. De CUTOFF-knop blijft werken; een step zet het filter vanaf de knopstand verder open.

## Subdivisions

Houd UP (0, triplet) vast en tik een toets. Recht zit op de witte toetsen, triolen op de zwarte.

| C | D | D# | E | F | F# |
|---|---|---|---|---|---|
| 1 | 2 | 3 | 4 | 8 | 12 |

Op G, G# en A wordt het ringmodulatie: het kristal schakelt de gate, en dus het volume, op een heel veelvoud van de nootfrequentie. Op A#, B en hoge C wordt het FM: dezelfde klok zet de toonhoogte van de oscillator even snel omhoog en omlaag, en de gate blijft open. Beide volgen de noot en niet het tempo, zodat de boventonen harmonisch blijven.

| G | G# | A | A# | B | hoge C |
|---|---|---|---|---|---|
| ring 2× | ring 4× | ring 8× | FM 1× | FM 2× | FM 3× |

De diepte van de FM is de LFO-diepte van de noot: FUNCTION + TIME MODE vasthouden + toets. Elke stand is 2 halve tonen op en neer, van 2 (C) tot 26 (hoge C); zonder keuze 14. Heel lage en heel hoge noten gaan minder ver, omdat de toonhoogtespanning daar ophoudt (lage C, een octaaf lager: 10). Heeft de noot ook een LFO, dan delen ze de diepte. Diepe FM kan iets hoger klinken dan de noot; dat hoort bij een oscillator die per octaaf wordt gestuurd. FM zit ook op CV OUT, niet op MIDI out.

In patronen van een vorige versie klinken G# t/m hoge C hierdoor anders.

Gewone subdivisions (2, 3, 4, 8 en 12) hebben nu een gate van 25% van elke herhaling, in plaats van 50%; de laatste gate bij slide blijft open. Onverdeelde noten zijn ongewijzigd. Bij ringmodulatie schakelt de gate 50/50 en gaat de gate in het laatste achtste van de noot dicht, behalve bij slide. Stem de TD-3 zuiver: de modulator staat vast op A = 440 Hz, dus een ontstemde oscillator geeft zweving. Bij een slide springt de modulator direct naar de nieuwe noot. Hoe sterk het effect is hangt af van hoe snel de analoge VCA de gate volgt en kan per apparaat verschillen; op de geteste TD-3-MO klinkt het stabiel.

Tot en met 12 herhaalt MIDI out mee; vanaf G gaat er een lange noot uit. Subdivisions, beweging, LFO, effecten, vibrato en punch staan in ongebruikte delen van de EEPROM (0x2800, 0x3200 en 0x3400), los van het patroon. SynthTribe bewaart ze niet.

## Cutoffbeweging en LFO

FUNCTION + SLIDE kiest per noot: slide naar de cutoff van de volgende noot, open (naar 80) of dicht (naar 0; zonder eigen cutoff vanaf 80). Met subdivisions, tot en met 12, krijgt elke herhaling een eigen stand. Alles gaat ook via de cutoff-CC's naar buiten. FUNCTION + SLIDE, ACCENT en TIME MODE werken ook na het loslaten, op de laatste noot.

Er is één LFO en die loopt altijd door. Per noot kies je hoe snel hij gaat en hoeveel je ervan hoort. Bij een andere snelheid gaat de golf verder waar hij was. Een noot zonder LFO hoort niets; de golf loopt daar stil door op de laatst gebruikte snelheid. Hij begint dicht bij START.

| Toets | C | C# | D | D# | E | F | F# | G | G# | A | A# | B | hoge C |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Steps per golf | uit | 1 | 2 | 3 | 4 | 6 | 8 | 12 | 16 | 24 | 32 | 64 | 128 |

Kies je alleen een snelheid, dan krijgt de noot de halve diepte; kies je alleen een diepte, dan 16 steps. In PITCH MODE loopt de LFO door op het huidige tempo. Patronen van een vorige versie houden hun LFO: 1, 2 en 4 maten worden 16, 32 en 64 steps.

## Vibrato

DOWN en UP samen, terwijl je een noot vasthoudt of net na het loslaten, zet vibrato op die noot aan of uit. De toonhoogte gaat een kwarttoon (50 cent) omhoog en omlaag, met één golf per step, dus altijd op het tempo, ook bij een externe klok. Beide octaaflampjes branden zolang je de noot vasthoudt. Vibrato zit ook op CV OUT, niet op MIDI out.

## Punch

Een extra klap in de eerste 4 tot 12 ms van een noot. ACCENT en SLIDE zijn los te kiezen en werken ook samen.

| Vasthouden + toets | C | D | E | F en hoger |
|---|---|---|---|---|
| ACCENT | Uit | Klik: filter 4 ms helemaal open | Pomp: 12 ms accent met snelle gatepulsen, die de accentcondensator laden | Beide |
| SLIDE | Uit | Begint 1 octaaf hoger en valt terug | Begint 2 octaven hoger | Begint 1 octaaf lager |

De val loopt door de slidecondensator, dus SLIDE TIME bepaalt hoe lang hij duurt.

Per noot: in PITCH MODE, bij een ingehouden of net ingevoerde noot.

Live: houd buiten PITCH MODE tijdens het afspelen ACCENT (klik en pomp) of SLIDE (1 octaaf) in. Elke noot krijgt de punch tot je loslaat, in plaats van die van de noot zelf. Met een toets erbij kies je een andere stand. Kort tikken, onder 0,15 seconde, kiest nog steeds sectie A of B. Het werkt ook samen met de punch-in FX hieronder.

MIDI out verandert niet. Bij subdivisions en ringmodulatie pulst de gate niet extra mee en krijgt alleen de eerste herhaling de punch.

## Klokeffecten

De chip krijgt het geluid niet binnen. Hij maakt de filterspanning en de toonhoogte met snelle pulsen (25 en 10 kHz), die normaal worden weggefilterd. Een klokeffect zet die pulsen vanuit het kristal op een verhouding van de noot, zodat ze hoorbaar moduleren. De gemiddelde spanning blijft gelijk.

| Doel | Toetsen: verhouding tot de noot |
|---|---|
| Uit | C |
| Oscillator (wit), klinkt als ringmodulatie, ook op CV OUT | D ½, E 1, F 1½, G 2, A 3, B 4, hoge C 8 |
| Filter (zwart) | C# ½, D# 1, F# 2, G# 3, A# 5 |

In vorige versies was dit andersom. Een effect dat al in een patroon staat blijft op dezelfde toets, en wisselt dus van filter naar oscillator of omgekeerd.

Per noot: DOWN + toets in PITCH MODE, bij een ingehouden of net ingevoerde noot.

Heb je in PITCH MODE nog niets ingevoerd, dan laat DOWN + toets het effect alleen horen.

Hoe sterk dit klinkt hangt af van de analoge schakeling en is nog niet op een echt apparaat gehoord. De browserproef bevat beweging, LFO, klokeffecten en ringmodulatie niet.

## Punch-in FX

Buiten PITCH MODE:

- DOWN + toets: oscillatoreffect (wit) of filtereffect (zwart), zolang de toets vast is.
- UP + witte toets: subdivision of ringmodulatie, zolang de toets vast is. C = tijdelijk geen subdivision; D/E/F = 2/4/8; G/A = ring 2/8, B/hoge C = FM 2/3 (met de diepte van de noot zelf).
- DOWN + UP + C#: de doorlopende live-LFO van 16 steps, zolang C# vast is.

Start en loslaten van een witte toets werken direct op het lopende step-raster. Je kunt een DOWN-effect en een witte UP-toets tegelijk vasthouden. De UP- of DOWN-knop hoeft niet ingedrukt te blijven.

### UP + zwarte toets: eenmalige punch op de volgende noot

| Toets | One-shot | Werking |
|---|---|---|
| C# | Filter Snap | Filter 4 ms maximaal open; de witte subdivision blijft actief |
| D# | Triplet | Drie staccato aanslagen gelijkmatig verdeeld |
| F# | Burst | Zes aanslagen op 12 slots: 0, 4, 7, 9, 10, 11 (steeds dichter op elkaar) |
| G# | Harmonic Punch | Ringmodulatie 4× de noot + filtersnap |
| A# | Acid Dive | FM 1× de noot + start een octaaf hoger, val via de slidecondensator, met filtersnap |

Druk eenmaal; loslaten annuleert niets en vasthouden herhaalt het effect niet. De laatste ingedrukte zwarte toets wacht op de eerstvolgende **nieuwe noot**; een rust of tie blijft ongemoeid. De hit geldt maximaal één step. Daarna keert een nog vastgehouden witte toets terug, anders de opgeslagen subdivision. C# legt alleen een punch bovenop de witte FX. STOP wist een lopende en wachtende hit. Een zwarte toets verandert nooit het opgeslagen patroon of de EEPROM; in PITCH MODE behouden alle toetsen hun bestaande opgeslagen betekenis. De live ring/filtersnap/pitchval hangen af van de analoge schakeling; hardwaretest blijft nodig.

## Cutoff naar andere synths

De cutoff per step gaat naar MIDI out en USB op CC 74, 107, 40, 50 en 69 tegelijk. Onder "CC's aanpassen" in de installer kun je dat wijzigen. CC 102 en 33 staan standaard uit, want DSI/Sequential luistert ook naar CC 74.

| CC | Synths |
|---|---|
| 74 | Roland, Yamaha, TB-03, TB-3, Avalon, TD-3-MO; op DSI/Sequential telt hij op bij de eigen cutoff |
| 107 | MAM MB33 II, omgekeerd (0 = open) |
| 40 | Access Virus |
| 50 | Waldorf Pulse, Microwave II/XT, M |
| 69 | Waldorf Blofeld, Micro Q |
| 102 | DSI Mopho, Tetra, Prophet 08, Rev2, OB-6 |
| 33 | Sequential Pro 3, Take 5 |

Een CC kan op een ander merk iets anders regelen. Verandert er meer dan de cutoff, laat dan alleen de CC van die synth aan. Elke CC kost op MIDI out ongeveer 1 ms vlak voor de noot. Patronen zonder cutoff sturen niets.

## Accent op andere 303-clones

Gewone noten gaan uit op velocity 63, accenten op 125. Slide is een overlappende noot.

| Synth | Accent vanaf |
|---|---|
| Avalon | 64 |
| Devil Fish (MIDI-in) | 64 of 65, instelbaar |
| TD-3 | 97, instelbaar |
| TB-03, TB-3 | 100 |
| x0xb0x, Acidlab Bassline 3, MIDIBass 303, TM3030 | 101 |
| TT-303 | 112 of 113 |
| MAM MB33 II | 120 |

## Installeren

Open **https://plieuw.github.io/td3mod/** in Chrome of Edge op een computer en volg de stappen. De pagina maakt de firmware uit de officiële 1.3.7 en zet hem via USB op het apparaat.

Installeer eerst de gewone 1.3.7 en controleer geluid, knoppen en filter. Een reservekopie met SynthTribe bevat de cutoffwaarden niet. De speelbare proef staat op https://plieuw.github.io/td3mod/proef/.

## Zelf bouwen

Nodig: Python 3, `gcc-arm-none-eabi` en Node 22 voor de tests.

```sh
sh tests/extern.sh
python3 firmware/build.py extern/td3-re/fw/td3_1.3.7_official.syx
python3 tests/rekenen.py   # een paar seconden; de rest duurt minuten
node tests/invoer.mjs
node tests/opslag.mjs
node tests/midi.mjs
node tests/subdivisie.mjs
node tests/modulatie.mjs
node tests/ringmod.mjs
node tests/fm.mjs
node tests/punchin.mjs
node tests/meeluisteren.mjs
node tests/vibrato.mjs
node tests/punch.mjs
node tests/punchmix.mjs
node tests/lfo.mjs
node tests/lfosnel.mjs
node tests/lfostil.mjs
node tests/lfolive.mjs
node tests/oneshot.mjs
node tests/playled.mjs
python3 tests/installer.py extern/td3-re/fw/td3_1.3.7_official.syx   # nodig: playwright
```

## Indeling

- `firmware/addon.c`: de nieuwe sequencer, verdeeld over `firmware/src/`:
  - `stock.h`: alles met een vast adres: functies en geheugen van de originele firmware, en de hardware. `state.h`: al het eigen geheugen, en wat bij een patroon wordt bewaard. `packed.h`: waarden van 1, 2 of 4 bits per noot.
  - `tone.c`: filter, toonhoogte, modulatie en punch. `motion.c`: cutoffbeweging, LFO en vibrato. `repeats.c`: subdivisions, ringmodulatie en FM. `midi.c`: noten en cutoff over MIDI.
  - `player.c`: de haken in de originele sequencer. `storage.c`: laden, bewaren en kopiëren.
  - `entry.c` en `preview.c`: invoer in PITCH MODE en wat je daarbij hoort. `live.c`: punch-in FX. `keys.c`: verdeelt de toetsen.
  - Het cutoffmaximum is `CUT_MAX` in `tone.c`, de accentvelocity `VEL_ACC` in `midi.c` (en in `build.py`).
- `firmware/build.py`: bouwt de code en de webinstaller, en legt vast welke plekken in 1.3.7 worden aangepast.
- `tests/`: draait de firmware op een geëmuleerd MO-bord. `rekenen.py` controleert het rekenwerk op de pc zelf. `vergelijk.mjs` vergelijkt met het origineel, `zelfde.mjs` vergelijkt twee versies van de add-on bij willekeurige bediening.
- `browserproef/`: speelbare proef. Start met `python3 -m http.server` in die map. Deze gebruikt een aangepaste td3-base; de wijzigingen staan in `bron.txt`.

## Met dank aan

[td3-base en td3-re](https://github.com/garyburton) van Gary Burton, de [jamtronix-wiki](https://wiki.jamtronix.com/td-3/) en het onderzoek van [rv0](https://rv0.be) en [303patterns](https://303patterns.com/td3-midi.html).

Licentie: MIT, behalve `browserproef/`: die bevat aangepaste code van td3-base en blijft MPL-2.0 (zie `browserproef/LICENSE.txt`). Bevat geen firmware van Behringer. Niet verbonden aan Behringer; TD-3 is een merk van Behringer.
