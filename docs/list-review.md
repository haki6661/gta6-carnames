# Review of the source list (2026-12-10)

A second pass over the list this data started from, by a research agent, against GTABase and
gta.wiki. Row numbers are lines of that original list of 320 rows, which is no longer in the
repository; every row also names the model key. Its join and its corrections are worked into
`data/vehicles.csv` (the reason and the sources of each change are in that row's `notes`).
Nothing here was checked in the game.


Reviewed 2026-12-10. Nothing in the repository was changed.

**Read this first**

- **The file changed under me.** While I worked, `data/vehicles.csv` was replaced by the new
  model-keyed file (commit 602b5f3, 300 rows, plus `unmatched.csv`). I had only read the old file's
  first six columns by then, so everything here refers to the **original 320 rows**, recovered from
  my own transcript into `orig/vehicles_first6.txt` in the scratchpad. `notes`/`source_url` of the
  old file were not re-read for all rows.
- **Row numbers are file line numbers of the original file** (header = line 1, first vehicle = row 2,
  last = row 321). Every row also carries the `model_key`, which is the stable handle for the new file.
- "Read in a source" = I fetched the page and the statement is on it. "Inference" = my conclusion.
  Each section separates them.
- GTABase blocked bulk access (HTTP 429 after a burst, and its list JSON is refused). I fetched about
  110 single vehicle pages slowly; not every vehicle was reachable because GTABase slugs follow old
  GTA V names and cannot always be guessed.

Files:

- `vehicle-fixes.csv` – the join, one line per original row.
- `vehicle-corrections.csv` – 91 proposed field changes, one per line, with sources.
- `vehicle-review.md` – this file.

Sources used (all fetched 2026-12-10):

| Short | URL | What it gives |
|---|---|---|
| tsv | https://raw.githubusercontent.com/NotHGM/gta6-hash-database/main/data/game/vehicles.tsv | model key, display name, make (324 models) |
| GTABase | https://www.gtabase.com/gta-6/vehicles/<slug> (some only under /vehicles/gta-6/<slug>) | Manufacturer, **Model ID**, "Based on (Real Life)", base model of standouts |
| gta.wiki | https://gta.wiki/w/<Page> and https://gta.wiki/w/Vehicles_in_GTA_VI | design paragraph per vehicle, GTA VI make, old/new names |
| Fandom | https://gta.fandom.com/wiki/Vehicles_in_GTA_VI | vehicle list with makes (partly stale pre-release text) |
| GTABoss | https://www.gtaboss.gg/gta-6/vehicles/<make-model> | one-line "inspired by" (often the same wording as GTABase, so not clearly independent) |
| TheBestMods | https://thebestmods.com/gta-6/cars-vs-real-life | table of ~140 cars |
| aviation | https://aerocorner.com/blog/gta-6-aircraft-real-life/ , https://boltflight.com/real-world-aircraft-behind-gta-vi-the-planes-rockstar-rebuilt/ | aircraft |

gta6vehicles.org was looked at and **not used**: its entries contradict themselves (the Zombie Bobber
text names a Suzuki SV650 and a Harley Softail in the same card) and it lists GTA V makes.
PakWheels and The Tab had none of the 19 unresolved vehicles.

---

## 1. Join to model keys

Result in `vehicle-fixes.csv`: **182 exact, 63 normalized, 22 guessed, 53 none** (320 rows).

- *exact*: make and display name identical to the tsv.
- *normalized*: same name after moving/adding the year tag, case or punctuation; includes 13 rows
  where the name fits but the **make differs** (flagged `MAKE DIFFERS` in the remark).
- *guessed*: the name in the list is not the game's name; tied by model key, by a source that states
  the old/new name, or by elimination. The remark says which, and whether a Model-ID source confirms it.
- *none*: no model. `model_key` is empty; the remark names the base model where there is one.

### 1.1 What the 53 "none" rows are (inference from the sources named)

| Kind | Rows | Basis |
|---|---|---|
| Police / lifeguard / taxi variants of a normal model (27) | 229, 231-235, 238, 240, 242, 243, 246-248, 250-259, 311, 312, 314, 315, 317 | Read: Fandom list says "Many police vehicles are modified variants of standard vehicle models ... rather than separate models"; gta.wiki lists them as "(police)" / "(taxi)" variants; GTABase pages for them have a "Base Model" and no Model ID |
| Standouts (uniquely named builds) (2) | 11 Venturas BLVD Elegy, 56 Trippin' Picador | Read: GTABase pages `venturas-blvd-elegy-90`, `trippin-picador` ("Base Model: Picador '72") |
| GTA V / GTA Online names that are not GTA VI models (17) | 21 Itali GTO, 28 Omnis e-GT, 44 Buccaneer Custom, 54 Sabre Turbo, 62 Virgo Classic, 72 Dominator GTX, 77 Faction Custom Donk, 92 Primo Custom, 100 Tailgater, 117 Seminole Frontier, 155 Terminus, 184 Mixer, 190 Phantom, 215 Bati 801, 216 Faggio, 287 Tropic, 293 Luxor | Read: absent from tsv and from the gta.wiki GTA VI list. Inference: Atlas carried them over from older lists |
| Second row for a model that already has one (5) | 74 Ganado Retro Build (=73), 204 Tow Truck (=188), 225 Sovereign (=226), 228 Zombie Chopper (=227), 152 Bison 900 monster truck (=138) | see section 2.1 |
| Other (2) | 289 Blimp, 257 Police Ghost (Stanier LE) | Blimp: GTABase has a page without Model ID. Police Ghost: found in no source at all |

### 1.2 Models in the tsv with no row in the list (58)

Named vehicles (worth a source row): `pulsebike` Pulsebike (Western), `cruiser` Cruiser (Walter),
`apc` APC (Hauners), `ridgway` Ridgway (Hauners), `sprayer` Sprayer and `spreader` Spreader
(Jack Sheepe), `blade500` 500 (Blade), `tao` Tao (Nagasaki), `tribike` Aerobike (Endurex),
`bmx` BMX (Tuff), `forklift` Lifta (HVY), `bison4` '95 Bison (Bravado), `reclaimerclassic`
'70 Reclaimer (Vapid), `scorcher` Scorcher (Del Perro), `wheelchair` Wheelchair (Obey),
`tankercar` TR5000 (XTRX), `train` AML 205 and `traincar2` AML C2 (AmLoco), `freight` Freight Train,
`dzy80` DZY 80, `dzy200` DZY 200, `inflatableflamingo` Inflatable Flamingo, `quadtrailer`,
`baletrailer`, `trailerboats2` Boat Trailer.

No display name in the tsv: `muckspreader` (Jack Sheepe), `digger` (Brute), `rentalbus` (Declasse),
`metrotrain2`, `metromule`, `freightcar`, `freighttrailer`, `inflatabletowring`, `bus2_dmg` (Whiffler),
`trailerbaggage2` (HVY), and the trailers `trailersmall`, `trailerwyman`, `trailerboats1/4/5`,
`graintrailer`, `trailerjetfuel`, `traileradvert`, `trailergenerator`, `trailersmoker`,
`trailermotorbike`, `trailerlivestock`, `trailergooseneck`.

Display "Trailer" (9 keys): `traileruld1`, `traileruld2`, `trailerbox`, `trailerfood`, `trailertip`,
`trailercar`, `trailerfuel`, `trailers`, `trailerboats3`. Also `bus2_frag` ("Bus", second key of the bus).

Real-world identifications I happened to read for some of these (gta.wiki, one source each):
500 = Skater 388 / P360 powerboat; Tao = Yamaha 242 Limited jet boat; Cruiser = beach cruiser
bicycle (also GTABase).

### 1.3 Differences to the new `data/vehicles.csv` (commit 602b5f3)

The new file's join agrees with mine except here:

| Key | New file | My result |
|---|---|---|
| `buffalo6` ('19 Buffalo) | took Atlas row "Bravado Buffalo" (row 46) | row 47 "Buffalo STX" is this car (Read: GTABase page `buffalo-stx` is titled "Bravado Buffalo '19", Model ID buffalo6; gta.wiki "2019 Bravado Buffalo (formerly Buffalo STX)"). Row 46 is a second row for the '07 Buffalo |
| `gauntlet5` ('69 Gauntlet Custom) | no source row | row 48 "Gauntlet Classic" (Read: GTABase page `gauntlet-classic` = "Bravado Gauntlet Custom '69", Model ID gauntlet5) |
| `dinghy` (Como, Dingus) | no source row | row 278 "Nagasaki Dinghy" (Read: gta.wiki "The Como (formerly named Dinghy) ... Dingus in GTA VI"; GTABase Model ID dinghy) |
| `jet` (020, Bottcher) | no source row | row 303 "Jet" (Read: gta.wiki "The Bottcher 020 (formerly named Jet)"; GTABase Model ID jet) |
| `speeder700gt` (700 GT, Speeder) | no source row | row 279 "Pegassi Speeder" by name only; the real boat differs, see 2.3 |
| `ambulance2` (Ambulance, Interstate) | no source row | row 230 (Atlas slug `interstate-ambulance`; GTABase "Interstate Ambulance", Model ID ambulance2) |
| `voyager` (Voyager, no make) | no source row | row 269 "Cruise Ship" – inference only (real model "Voyager class"). GTABase calls the cruise ship "Reef Clipper II" by Reef, so the display string is unconfirmed |
| `lurepredator` (no display, make "Lure Predator") | key dropped from the file | row 277 L35P (Read: gta.wiki S23 CCS page: "the L35P's internal name being 'Lure Predator'") |

Three display names in the tsv equal the make and look like placeholders: `airgator` "Airgator",
`bombora` "Bombora", `calder` "Calder", plus `willard` "Willard". Read: gta.wiki and GTABase name these
vehicles Airboat 09, S23 CCS, CB69 (and, by elimination, Transient). Read: gta.wiki also says the
`seashark` jet ski is now called "Hydroblast" with Seashark as the make, while the tsv display says
"Seashark". Inference: for these five keys the text the game really shows needs checking on the
console before a rename is built on the tsv's display column.

---

## 2. Problems in the list

### 2.1 Duplicates

| Rows | Problem | Fix |
|---|---|---|
| 15 + 46 | "Buffalo '07" and "Buffalo" are the same model `buffalo` (Read: GTABase slug `buffalo` = Buffalo '07) | drop 46 |
| 188 + 204 | "Yankee '80" and "Tow Truck": game key `towtruck` displays as '80 Yankee (Read: tsv; GTABase Yankee '80 has Model ID towtruck; GTABase's own "Vapid Tow Truck" page says 1980s International Harvester S-Series) | drop 204 |
| 226 + 225 | "Sovereign 107" and "Sovereign": only `sovereign107` exists (Read: GTABase slug `sovereign` is titled "Western Sovereign 107") | drop 225 |
| 227 + 228 | "Zombie Bobber" and "Zombie Chopper": only `zombieb` exists (Read: GTABase slug `zombie-chopper` is titled "Western Zombie Bobber") | drop 228 |
| 73 + 74 | "Ganado" and "Ganado Retro Build": one key `ganado`, same real car in both rows | drop 74 (inference) |
| 216 + 220 | "Pegassi Faggio" and "Taci Ragno": Read: GTABase slug `faggio` is titled "Taci Ragno", Model ID ragno | drop 216 |
| 293 + 296 | Luxor and Shamal, both Learjet 45; only `shamal` exists | drop 293 |
| 280 + 281 | Cretacean and Fortune, same trawler text; both keys exist | keep both, not a duplicate |
| 267 + 286 | Clarion and Squalo, both "Cigarette 38 Top Gun"; both keys exist | keep; Squalo not checked |
| 233 + 234 | "Buffalo Police Cruiser" and "Buffalo Pursuit '19": gta.wiki has one police Buffalo (2019) | probably one variant |

No two rows of the list are literally identical, and after the join only `buffalo` is claimed twice.

### 2.2 Make disagrees with the tsv

| Row | List says | tsv make | Second source |
|---|---|---|---|
| 24 Sultan | Karin | **Emperor** | GTABase "Emperor Sultan"; gta.wiki "by Emperor in Grand Theft Auto VI" |
| 55 Stallion | Declasse | **Classique** ('68 Stallion) | GTABase |
| 67 Chino | Vapid | **Dundreary** ('65 Chino) | GTABase; gta.wiki "Dundreary in GTA VI" |
| 160 Wastelander | MTL | **HVY** | GTABase |
| 199 Caddy '82 | Nagasaki | **Maibatsu** | Fandom list |
| 200 Fieldmaster '99 | Stanley | **Jack Sheepe** | Fandom list |
| 271 Marquis | Dinka | **Calder** | GTABase |
| 288 Seashark | Speedophile | **Seashark** | GTABase, gta.wiki |
| 292 Cargobob | Buckingham | **Hauners** | Fandom list |
| 295 Nimbus | Buckingham | **Lapwing** | GTABase, Fandom, aerocorner |
| 308 Streamer 216-C | Mammoth | **Lapwing** | GTABase, gta.wiki, aerocorner |
| 309 Buzzard (and 251) | Nagasaki | **Bottcher** | Fandom list |
| 278 Dinghy | Nagasaki | **Dingus**, name Como | gta.wiki, GTABase |
| 279 Speeder | Pegassi | **Speeder**, name 700 GT | gta.wiki |
| 276, 277, 248 | Lure | **Lure Predator**, names L20S / L35P | GTABase |
| 230 Ambulance | (empty) | **Interstate** | GTABase |
| 267 Clarion | (empty) | **Clarion** | gta.wiki "Clarion Clarion" |
| 303 Jet | (empty) | **Bottcher**, name 020 | gta.wiki, GTABase |
| 310 Sea Sparrow | (empty) | **Nagasaki** | GTABase |
| 269 Cruise Ship | (empty) | (empty), name Voyager | unconfirmed |

Spelling only: tsv writes `Granforma` (list: GranForma), `FAN-E` (Fan-E), `P-996 LAZER` (P-996 Lazer),
`'59 Devanity` (DeVanity). Wrong year: row 69 "Dominator '67" is `'65 Dominator` in the game.

### 2.3 Wrong real-world identifications (two sources against the list unless stated)

| Row / key | List | Sources say |
|---|---|---|
| 134 `rancher` | Chevrolet Suburban | Chevrolet **K5 Blazer** (GTABase "Chevrolet K5 Blazer (1973–1991)"; gta.wiki) |
| 177 `speedo` | Chevrolet Express (2003+) | **Ford E-Series (2008–2014)** (GTABase; gta.wiki "The Speedo returns, now based on the 2008–2014 Ford E-Series") |
| 301 `crake`, 238 | Eurocopter EC135 | **Airbus Helicopters H120** (EC120), EC135 only for doors and rotor (GTABase; gta.wiki) |
| 204 Tow Truck | Ford 1970s F-Series wrecker | International Harvester S-Series (GTABase tow-truck page); row is a duplicate anyway |
| 279 `speeder700gt` | Cherubini Classic 20 | Frauscher 1017 GT (gta.wiki only; the Cherubini was the GTA V Speeder) |
| 230 `ambulance2` | Chevrolet Express 3500 | **Conflict**: gta.wiki says International MV Series ambulance; GTABase says Express 3500. Inference: the Express belongs to the Declasse ambulance (row 239), whose cab gta.wiki describes as Burrito/Express-based |
| 220 `ragno` | Vespa GTS | Piaggio Vespa LX / Primavera, GTS rear only (GTABase; gta.wiki) |
| 91 `primo` | Pontiac Bonneville | sources split: GTABase "Late 80's Pontiac Bonneville", gta.wiki "fourth generation Cadillac Seville". Leave medium |
| 121 `baller2` | Range Rover Sport | GTABase says Range Rover (L405). Not checked further |

Rows 202, 205, 276, 304, 319 hold a brand-level guess (Ford, Dodge, Contender Boats, Cessna, New
Flyer) that the model-level sources contradict; see section 4.

### 2.4 Manufacturer field: inconsistent or not a manufacturer (inference unless a URL is given)

| Value | Rows | Proposed |
|---|---|---|
| `Range Rover` | 121, 122 | `Land Rover`, model "Range Rover Sport" / "Range Rover (L460)" |
| `Rauh-Welt` with model "Porsche 911 (930)" | 30 | `Porsche` / "911 (930), RWB build" |
| `International` with model "Harvester S-Series" | 188 | `International Harvester` / "S-Series" |
| `Contender` vs `Contender Boats` | 248, 253, 261, 277, 283 vs 276 | one spelling (`Contender`); row 276 changes anyway |
| `New Flyer` vs `New Flyer (NFI Group)` | 320 vs 319 | `New Flyer`; row 319 changes anyway |
| `Eurocopter` vs `Airbus Helicopters` | 237, 238, 297, 301 vs 300 | same company; pick one convention (e.g. the name at the time the type was built) |
| `Dodge` "Ram Quad Cab (4th gen)" vs `Ram` | 135 vs 136, 137, 231 | 4th-gen Ram was sold as Dodge Ram until 2010, then Ram; either is defensible, be consistent |
| `Piaggio` "Vespa" vs `Vespa` "GTS" | 216 vs 220 | `Piaggio` |
| `Diamondback` | 229, 260 | `Diamondback Airboats` |
| `American` | 196 | `American Hoist & Derrick` |
| `Horizon` "Power Catamarans PC60" | 262 | `Horizon Yachts` / "PC60" (gta.wiki CB69: "Horizon Power Catamarans PC60") |
| `Adjutor` "Yachts" | 271 | `Adjutor Yachts`, model empty (GTABase: "Adjutor Yachts") |
| `Pride` | 209 | `Pride Mobility` |
| operators, not builders: `Royal Caribbean`, `Water Taxi Miami`, `Citi Bike`, `Bird`, `Goodyear` | 269, 275, 318, 316, 289 | acceptable as the recognisable name; do not treat as manufacturer in `makes.csv` votes |
| tuner / coachbuilder: `Brabus`, `Orange County Choppers`, `Mercedes-Maybach` | 13, 208, 78 | fine, but they distort make votes (Benefactor = Mercedes-Benz) |
| model filled, manufacturer empty | 153, 160, 241, 245, 251, 278, 280, 281 | 251 → `MD Helicopters` (as row 309). 245 M1 Abrams and 241 Defender-class have real builders (General Dynamics; SAFE Boats – my knowledge, not checked). The rest are generic or fictional |

Format: year ranges use both "1977–1979" and "1963-66"; years stand sometimes before the model
("1970 Ranchero"), sometimes in brackets ("Ranchero (1970)"). The new README says the generator
strips brackets and leading years, so only the dash style matters.

---

## 3. The three disputed makes

| Vehicle | tsv model key | tsv make | tsv display | Other sources read |
|---|---|---|---|---|
| Zorrusso | `zorrusso` | **Granforma** | Zorrusso | GTABase: Manufacturer Granforma ("changed from Pegassi in GTA Online to a new brand, GranForma"); gta.wiki: "Pegassi in GTA Online, and Granforma in GTA VI" |
| Furia | `furia` | **Piccia** | Furia | GTABase: Manufacturer Piccia (its prose once writes "Piccio"); gta.wiki: "Grotti in GTA Online, and Piccia in GTA VI" |
| Sirius cars | `transgressor`, `sungrazer` | **Sirius** | (empty), '61 Sungrazer | GTABase: Sirius for both; gta.wiki: "1967 Sirius Transgressor", "1961 Sirius Sungrazer" |

So: Granforma, Piccia, Sirius. Pegassi, Grotti/Piccio and Dundreary/Declasse are GTA Online makes or
misspellings. Sirius is a make with two models, not a model. The Transgressor's display name is
empty in the tsv; both other sources call it Transgressor with year 1967.

Real cars, read in GTABase and gta.wiki, both agreeing: Zorrusso = Italdesign Zerouno (Duerta),
Furia = Pininfarina Battista, Sungrazer = 1960–1961 Mercury Comet, Transgressor = 1969–1970 Mercury
Cougar. All four can go to `high`.

---

## 4. The 19 `low` rows

Confidence as defined in the task. "GTABase blank" means its page exists and has no "Based on" field.

| Row | Vehicle (key) | Proposed real make + model | Conf. | Read in |
|---|---|---|---|---|
| 56 | Trippin' Picador (standout of `picador`) | Chevrolet El Camino (1971–1972) | high | https://www.gtabase.com/gta-6/vehicles/trippin-picador ("Chevrolet El Camino", base Picador '72); https://gta.fandom.com/wiki/Picador ("based on the 1971–1972 Chevrolet El Camino") |
| 150 | '77 Bandito (`bandito`) | **still unknown** – a generic single-seat sand rail | low | GTABase blank: https://www.gtabase.com/gta-6/vehicles/bandito-77 ; https://gta.wiki/w/Bandito describes a sand rail, names no model; web search found none |
| 172 | Taco Van (`taco`) | GMC Value-Van / Chevrolet Step-Van food truck (derived from the Boxville) | medium | https://gta.wiki/w/Taco_Van ("essentially an extended variant of the Boxville"); https://gta.wiki/w/Boxville ; https://www.gtabase.com/gta-6/vehicles/boxville ("GMC Step Van"). GTABase taco-van page blank |
| 185 | TH42 Telehandler (`telehandler`) | JCB 512-26 telehandler | medium | https://gta.wiki/w/TH42_Telehandler ("appears to be based on the JCB 512 26TC"). https://www.gtaboss.gg/gta-6/vehicles/th42-telehandler says only "Telescopic handler"; GTABase blank |
| 201 | Furrow TC 2350 (`furrowtc2350`) | New Holland, **model unknown** | low | https://gta.wiki/w/Furrow_TC2350 ("based on the New Holland tractors"); GTABase and GTABoss blank |
| 202 | '32 Golfer (`golfcarthotrod`) | AGC California Roadster golf cart (1932-roadster style) | medium | https://gta.wiki/w/Golfer ; GTABase blank (https://www.gtabase.com/gta-6/vehicles/golfer) |
| 205 | Aphid (`aphid`) | Motoped Cruzer | medium | https://gta.wiki/w/Aphid ; GTABase (https://www.gtabase.com/gta-6/vehicles/aphid) and GTABoss blank |
| 222 | Crusher (`crusher`) | **still unknown** – a 1970s-style bicycle | low | https://www.gtabase.com/gta-6/vehicles/crusher (Bike, model year 1970, nothing else); https://www.gtaboss.gg/gta-6/vehicles/walter-crusher ; gta.wiki has no page |
| 227 | Zombie Bobber (`zombieb`) | Harley-Davidson Fat Bob / Iron 883, bobber build | medium | https://www.gtabase.com/vehicles/gta-6/zombie-chopper ; https://www.gtaboss.gg/gta-6/vehicles/western-zombie-bobber . Dissent: https://gta.wiki/w/Zombie_Bobber says Exile Cycles CrossBones HotRod |
| 229 | Airboat 09 Police (variant of `airgator`) | Diamondback Airboats airboat (model line disputed) | medium | https://www.gtabase.com/gta-6/vehicles/will-o-the-wisp-airboat ("Diamondback Hunting & Fishing Airboat"); https://gta.wiki/w/Airboat_09 ("Diamondback Airboats, particularly their Work Boat series") |
| 232 | Bison 900 Police '95 (variant of `bison900`) | Dodge Ram, 2nd generation (1994–2001) | high | https://thebestmods.com/gta-6/cars-vs-real-life ("1994 Dodge Ram"); https://gta.wiki/w/Bison_900 |
| 238 | Crake Police (variant of `crake`) | Airbus Helicopters H120 (EC120 Colibri) – **not** EC135 | medium (base: high) | https://www.gtabase.com/gta-6/vehicles/crake ; https://gta.wiki/w/Crake |
| 239 | Ambulance '90s (`ambulance`, Declasse) | Chevrolet Express 3500 cab-chassis ambulance | medium | https://gta.wiki/w/Ambulance ; https://www.gtaboss.gg/gta-6/vehicles/ambulance . GTABase gives this identification to the *Interstate* ambulance instead |
| 244 | Brigade (`brigade`) | BAE Systems Caiman (CMTV) MRAP | high | https://www.gtabase.com/gta-6/vehicles/brigade ; https://gta.wiki/w/Brigade |
| 246 | Stockade Police '99 (variant of `stockade`) | International 4700 armored truck | high | https://www.gtabase.com/vehicles/gta-6/stockade ; https://gta.wiki/w/Stockade ; https://www.gtaboss.gg/gta-6/vehicles/stockade |
| 273 | Pontoon (`pontoon`) | **no real model** – generic self-propelled deck barge | low | https://gta.wiki/w/Pontoon ; GTABase blank (https://www.gtabase.com/gta-6/vehicles/pontoon) |
| 276 | L20S (`skivvy`) | Carolina Skiff DLV-series | medium | https://gta.wiki/w/L20S ; GTABase blank (https://www.gtabase.com/gta-6/vehicles/l20s) |
| 304 | 300-H (`duster2`) | Air Tractor AT-400 | medium | https://gta.wiki/w/Duster_300-H . Dissent: boltflight.com lists the 300-H among designs with "no obvious real-world parent" |
| 319 | Airport Bus (`airbus`) | NABI 40-LFW | medium | https://www.gtaboss.gg/gta-6/vehicles/airport-bus ; https://gta.wiki/w/Airport_Bus (design unchanged from GTA V, which "resembles two NABI buses: the 40-LFW and the CompoBus"). GTABase blank |

Inference, not read anywhere: 15 of the 19 now have a model, 3 are still unknown (Bandito, Crusher,
Pontoon), Furrow has a brand only. Five of them (185, 202, 205, 276, 304) rest on gta.wiki alone, which
hedges every statement ("appears to be based on"). GTABoss often repeats GTABase word for word, so I
did not count the two as independent, which is why rows 227 and 319 are `medium`.

---

## 5. Sample check

Seeded random sample (seed 20261210) of the original rows; second source = GTABase and/or gta.wiki.

### 25 `medium` rows

| Row | Vehicle | List | Second source | Result |
|---|---|---|---|---|
| 37 | Mamba GT | Shelby Cobra Daytona Coupe | GTABase, gta.wiki: Shelby Daytona Coupe | agree |
| 39 | Coquette '64 | Corvette C2 | GTABase, gta.wiki | agree |
| 67 | Chino | 1965 Lincoln Continental | GTABase same; gta.wiki 1962/1966 Continental | agree; **make is Dundreary** |
| 81 | FR36 | Infiniti G35 Coupe | GTABase, gta.wiki (V35) | agree |
| 86 | '85 Emperor | Cadillac Sedan de Ville | GTABase, gta.wiki (1977–80 de Ville, 1986–90 Brougham) | agree |
| 92 | Primo Custom | Cadillac Seville | no such model in tsv; gta.wiki Primo = Seville | not a model |
| 118 | Granger | Chevrolet Suburban | GTABase, gta.wiki (10th gen) | agree |
| 119 | Granger 3600LX | Suburban 2015–2020 | GTABase, gta.wiki (11th gen) | agree |
| 131 | '81 Walton | Chevrolet S-10 | GTABase, gta.wiki (1991–1993 S-10) | agree |
| 137 | Bison 3800 | Ram 3500 | gta.wiki: fifth-generation Ram Heavy Duty | agree (one source) |
| 140 | Contender | Toyota Tundra (Devolro Diablo) | GTABase, gta.wiki | agree |
| 152 | Bison 900 monster truck | Dodge Ram 2nd gen | variant; base agrees | not a model |
| 158 | Blast | Polaris Ranger | gta.wiki | agree (one source) |
| 177 | Speedo | Chevrolet Express | GTABase, gta.wiki: Ford E-Series 2008–2014 | **DISAGREE** |
| 204 | Tow Truck | Ford F-Series wrecker | GTABase: IH S-Series; duplicate of Yankee | **DISAGREE** |
| 212 | Carbon RS | Ducati 1199 | GTABase, gta.wiki (+ EBR 1190RS) | agree |
| 213 | Nimbe | Yamaha Zuma 125 | gta.wiki: Yamaha BWs 125 (the same scooter, sold as Zuma in the US – my knowledge) | agree |
| 220 | Ragno | Vespa GTS | GTABase, gta.wiki: Vespa LX / Primavera | **partly disagree** |
| 235 | Gauntlet Interceptor | 2018 Challenger SRT Demon | gta.wiki | agree; variant, not a model |
| 255 | Montagne Pickup (Lifeguard) | Ford Explorer Sport Trac | gta.wiki | agree; variant |
| 257 | Police Ghost (Stanier LE) | Ford Crown Victoria | found in no source | **cannot verify, vehicle itself unconfirmed** |
| 259 | Sovereign 107 Police | H-D Road King FLHP | GTABase, gta.wiki | agree; variant |
| 267 | Clarion | Cigarette 38 Top Gun | GTABase, gta.wiki (+ Cigarette 515) | agree |
| 290 | 015A | Boeing 767 | gta.wiki; GTABase blank | agree (one source) |
| 298 | Swift | AgustaWestland AW109 | GTABase, gta.wiki | agree |

Real-world disagreement in 3 of 25 (177, 204, 220); 1 unverifiable (257); 5 are not models of their own.

### 15 `high` rows

| Row | Vehicle | List | Second source | Result |
|---|---|---|---|---|
| 3 | Itali RSX | Ferrari SF90 Stradale | GTABase, gta.wiki | agree |
| 10 | Elegy 1990 | Nissan Skyline GT-R R32 | GTABase (Skyline GT-R), gta.wiki (R32 body, R33 front) | agree |
| 64 | Ruiner | Pontiac Firebird Trans Am | GTABase "Trans Am/Camaro", gta.wiki 3rd-gen Firebird + Camaro | agree |
| 72 | Dominator GTX | Ford Mustang | gta.wiki 6th-gen Mustang | agree, but **not a GTA VI model** |
| 79 | Windsor Drop | Rolls-Royce Dawn | GTABase, gta.wiki | agree |
| 106 | Stanier G2 | Ford Crown Victoria (2nd gen) | GTABase, gta.wiki | agree |
| 111 | Dubsta | Mercedes-Benz G-Class | GTABase, gta.wiki | agree |
| 115 | Jubilee | Rolls-Royce Cullinan | GTABase, gta.wiki | agree |
| 124 | Toros | Lamborghini Urus | GTABase, gta.wiki | agree |
| 147 | '67 Dominator Buggy | 1967 Mustang buggy | GTABase, gta.wiki | agree |
| 189 | MB2-10 | Freightliner Business Class M2 | GTABase, gta.wiki | agree |
| 190 | Phantom | Peterbilt 359 EXHD | gta.wiki (GTA V Phantom) | agree, but **not a GTA VI model** (only '81 Phantom Custom = GMC General) |
| 264 | Shasa | Sea Ray 350 Sundancer | gta.wiki | agree (one source) |
| 297 | SuperVolito | Eurocopter EC145 | GTABase, gta.wiki | agree |
| 312 | Granger Taxi | Chevrolet Suburban taxi | GTABase, gta.wiki | agree; variant |

No real-world disagreement in the 15 `high` rows. Three of them are not models of their own.

Inference: the `high`/`medium` labels are sound for the real-world identification. The list's main
weakness is not wrong cars but rows that are not GTA VI models and makes carried over from GTA V.

---

## 6. Limits

- Old `notes` and `source_url` columns were not re-checked row by row; the old file no longer exists
  on disk.
- Nothing was checked in the game. The tsv, GTABase's Model ID and gta.wiki's "internal name" remarks
  are all community extractions.
- Guessed joins without a Model-ID source: rows 107 (`willard`), 209 (`mobilityscooter` – the new file
  made the same choice), 262 (`calder`), 269 (`voyager`), 153 (`swamp`), 277 (`lurepredator`).
- Not checked at all: every `medium`/`high` row outside the sample and outside section 2.3 (about 230 rows).

## Second round: more sources, older games (2026-12-10)

Asked for: other sources for the vehicles that were skipped because their real brand is not
the brand of their make (39), and for the rows without a real vehicle (27). Looked at the
pages of the same-named vehicles of GTA IV, GTA V and GTA Online.

Read as pages: grandtheftwiki.com (an older wiki of its own, up to GTA V), the older-game
sections and the make pages of gta.wiki, gtaintel.com, gtaboss.gg, supercarblondie, games.gg,
retrogems.fr. Not readable: gta.fandom.com (HTTP 402) and gtabase.com (HTTP 403), so GTABase
only as search snippets. gtaboss often words things like GTABase and may not be independent;
retrogems.fr mislabels makes and counts for little.

Skipped vehicles (39): 23 confirmed, 8 refined, 5 contradicted, 3 with no further source
(Aphid, Shasa, '32 Golfer). Changed in `vehicles.csv`:

- Primo: Cadillac Seville (1992-97), was Pontiac Bonneville; no source read names the Bonneville.
- Verus: Honda FourTrax Rancher, was Polaris Sportsman.
- Mallard: Zivko Edge 540, was Extra EA-300 (only the wings).
- Manchez: down to `low`; "KTM 500cc" is GTABase only.
- Schafter V12: Mercedes-Benz S 65 AMG (W221), was Brabus E V12.
- Bogan: Dodge Stratus, was its twin Chrysler Sebring. '98 Feroci: Toyota Aristo, was its twin Lexus GS 300.
- Police Riot: Lenco BearCat, was BEAR. Intruder: Infiniti Q45 (2002-06).
- Written under the make's brand, the model unchanged: Buzzard (Boeing AH-6), Duster
  (Boeing Stearman 75), Bison 1800/3800 (Dodge Ram), Schutzen (Mercedes-Benz Maybach Vision 6),
  '80 Yankee (International S-Series).

Rows without a real vehicle (27): 15 found, 12 not found or generic objects. High: Blade 500
(Skater 388), '95 Bison (Dodge Ram 1994-2001), Scorcher (Saracen Zen), Ridgway (T17E1
Staghound), Furrow TC 2350 (New Holland TS6), '70 Reclaimer (Ford F-Series 1973-79), Bus (New
Flyer Xcelsior XN40), AML 205 (GE Genesis), AML C2 (Amtrak Viewliner). Medium, taken from the
older games' vehicle: Aerobike, APC, Lifta, Tao (sources conflict), Freight Train. Still
nothing: '77 Bandito, Pontoon, Sprayer, Spreader, Wheelchair, BMX, Cruiser, Crusher (a bicycle,
not a motorcycle), Pulsebike, DZY 200, DZY 80, TR5000.

Makes: Albany = Cadillac is documented since GTA IV (now `high`); Brute = GMC, Maibatsu =
Mitsubishi, Willard = Buick, Bottcher = Boeing, Stanley = New Holland, AmLoco = Amtrak and
Blade = Skater are `medium`. Calder gets no brand: its six boats come from five yards.
Nagasaki is Kawasaki in the older games, but its GTA VI vehicles are mostly Yamahas; left at
Yamaha, `low`.

27 vehicles stay skipped: their real brand really is another one than their make's (a Buick
and a Mercury under Albany, golf carts and an Isuzu under Maibatsu, a Shelby under Declasse).
Every changed row says so in `notes`, starting with "More sources 2026-12-10".

### Fandom and GTABase, read in a browser

Both refused automated fetches and were read by hand in Chrome afterwards. GTABase forbids
copying a substantial part of its database, so only the result cards of sixteen disputed
vehicles were looked at.

- Fandom agrees with gta.wiki on every older-game vehicle checked (21 pages), and names the
  real vehicle in the page title for seven new ones (Isuzu Elf, Riva 86 Domino, Horizon PC60,
  Skater 388, GE Genesis, Viewliner, New Flyer Xcelsior). Its GTA VI pages are still in their
  pre-release state, and Fandom and gta.wiki share their older text: a second copy more than
  a second source.
- Tao: Crownline 275 SS (GTABase, gtaboss, a Fandom page name) against gta.wiki's Yamaha 242
  Limited. Changed to the Crownline, `medium`; it now counts among the skipped vehicles.
- Shasa: Sea Ray 350 Sundancer has two more sources.
- 300-H: Fandom says Air Tractor AT-802, gta.wiki AT-400, GTABase nothing. Model open.
- Bogan: GTABase names both twins, Sebring and Stratus; Fandom only the Sebring.
- Manchez: GTABase says "500cc KTM", Fandom sees no clear model. Stays `low`.
- GTABase names no real vehicle for the Aphid, the '32 Golfer, the Caddys, the '77 Bandito
  and the Crusher (which it lists under Cycles); Pulsebike, Sprayer, DZY 200 and DZY 80 are
  not in its list at all.

### Pictures compared (2026-12-10)

For the rows the written sources leave open or disputed, the in-game picture (gta.wiki,
gtaboss) was put next to photos of the real candidates (image search, in a browser). This is
our own judgement by eye, on small pictures; each row says so in `notes` ("Pictures compared").

| Vehicle | Result |
|---|---|
| '77 Bandito | Chenowth sandrail (VW-powered): long flat hood, flat body sides, roof panel on a tube cage. New, `medium` |
| Tao | Yamaha 242 Limited: forward-swept tower, two-level open stern. Back from the Crownline 275 SS; the written sources stay split |
| '32 Golfer | AGC California Roadster confirmed, down to the flame paint. Now `high` |
| Crusher | a 1970 muscle bike in the Schwinn Sting-Ray pattern: banana seat, sissy bar, high-rise bars. New, `medium`; the brand is the type's best-known maker |
| 300-H | slim single-seater with a turbine nose, 2,180 kg: AT-400 family, not the much bigger AT-802 |
| '95 Trotter | Rexhall or Fleetwood Bounder cannot be told apart at this size. Unchanged |
| Aphid | engine and tank fit the Motoped Cruzer, the wheels are much smaller. Unchanged |
| Manchez | trellis frame and fuel cell: not a KTM enduro. Stays `low` |

Not compared: '82 Caddy (the Club Car DS came out in 1982, which fits the name), Marquis,
and the generic objects (Pontoon, TR5000, Wheelchair, BMX, Cruiser). No picture was found
for Pulsebike, DZY 200, DZY 80, Sprayer and Spreader; they may not be in the released game.

Walter now has a Schwinn and a Citi Bike and therefore no brand of its own; its two bikes
carry their brand in the name.

### Decisions (2026-12-10)

- Nagasaki is Yamaha (`medium`), after its GTA VI vehicles; the older games say Kawasaki.
- The 26 vehicles whose real brand is not their make's stay out.
- Two vehicles of one brand no longer share a name: `'15 Suburban` (Granger 3600LX) next to
  `Suburban`, `'00 Durango` (Dorado; the game itself has a label "Dorado '00") next to
  `Durango`, `'95 Explorer` (Montagne XL) next to `Explorer`, `'08 E-Series` (Speedo) next to
  `E-Series`, `'95 Ram 1500` ('95 Bison 900) next to `'95 Ram`. The years come from the spans
  the list names, except the Explorer's (our addition); "1500" for the Bison 900 is our
  choice, no source names its weight class.
- Left alike: Clarion and Squalo are both a Cigarette 38 Top Gun, under two different makes
  of the game.

### Cross-check of the table by a second reader (2026-12-10)

- **Ordinary words.** 116 rows are labels nobody knows by name: they were found because their
  text is one of our names. Where that text is an ordinary word (`Western`, `Blade`, `Coil`,
  `Bus`, `500`, 26 in all, `data/common-words.txt`) the label may stand for something else in
  the game, so 46 such rows are now left out. The price: those makes may keep their old name
  on some screen until the console shows which labels are really theirs.
- **Makes too uncertain for the table.** Lapwing and Whiffler are `low`, so their own text is
  not replaced; their vehicles were renamed all the same and would have read "Lapwing 172
  Skyhawk". Such a vehicle now carries its brand in the name ("Cessna 172 Skyhawk"), like a
  vehicle of a make without a brand.
- **Shorter texts.** 15 long brand names are written in their short form
  (`data/short-names.csv`) and 18 long model names were trimmed (`F-16` for `F-16 Fighting
  Falcon`, `Trans Am` for `Firebird Trans Am`). Own memory: 3,103 bytes instead of 3,632.
- Sharing of texts was checked to be the best possible for C strings; packing loses nothing.
